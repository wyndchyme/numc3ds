#include "global_resources.h"
#include "pack_extensions.h"
#include "global_resources_recovery.h"
#include "pack_stack_runtime.h"
#include "pack_storage_cache.h"
#include "server_pack_resources.h"
#include "pack_work.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "resource_pack_manager_view.h"
#include "../../diagnostics/resourcepack/application_trace.h"

static const char directory[] = "sdmc:/Minecraft 3DS";
static const char filename[] = "global_resource_packs.json";
constinit static WorldPackSelection *active{};
constinit static void *owner{};
constinit static char compiled[WT_FS_MAX_PATH]{};

static int equal(const WorldPackSelection *a, const WorldPackSelection *b) {
    if (a->count != b->count) {
        return 0;
    }
    for (u32 i = 0; i < a->count; i++) {
        if (!streq(a->packs[i].uuid, b->packs[i].uuid) || !streq(a->packs[i].version, b->packs[i].version)) {
            return 0;
        }
    }
    return 1;
}

static int install(void *game, const WorldPackSelection *selection, int reload) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_application_selection("global_install", directory, selection, reload));
    if (!global_resources_recovery_begin()) {
        DIAGNOSTIC_IF_ENABLED(
            NET_LOG_INFO, diagnostic_pack_application_stage("global_install", "recovery_lock_failed", directory, 0));
        return 0;
    }
    void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    int missing = 0;
    int result = 0;
    const char *stage = "resolve";
    void *stack = world_pack_selection_stack(selection, &missing);
    {
        if (!manager || !stack || missing) {
            goto done;
        }
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(stack, &entries);
        stage = "prepare_sources";
        for (u32 i = 0; i < count; i++) {
            if (server_pack_resources_contains(entries[i].pack) &&
                !server_pack_resources_prepare_native(entries[i].pack)) {
                goto done;
            }
        }
        PackStackRuntime *runtime = nullptr;
        char next[WT_FS_MAX_PATH] = {};
        if (selection->count || pack_extensions_active()) {
            stage = "compile_stack";
            runtime = pack_stack_runtime_begin_composed(
                manager, resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_WORLD], nullptr, stack,
                pack_catalogue_builtin_theme(0));
            int status = runtime ? 0 : -1;
            while (runtime && !(status = pack_stack_runtime_step(runtime))) {
                pack_work_sleep();
            }
            if (status != 1 || !wt_fs_copy_text(next, sizeof(next), pack_stack_runtime_path(runtime))) {
                goto release;
            }
        }
        reinterpret_cast<void (*)()>(SEAM_nngxWaitCmdlistDone)();
        stage = "activate_compiled";
        if (next[0]) {
            if (!server_pack_resources_activate(next)) {
                goto release;
            }
        } else {
            server_pack_resources_deactivate();
        }
        /* startup assembles the resource stack before native atlas construction, the native suppression byte
           defers consumer notification, Interactive changes use the normal listener-driven reload */
        if (!reload) {
            resource_pack_manager_view(manager)->reload_requested = 1;
        }
        reinterpret_cast<void (*)(void *, void **, int, int, int)>(SEAM_ResourcePackManager_setPackStack)(
            manager, &stack, 3, 1, 1);
        wt_fs_copy_text(compiled, sizeof(compiled), next);

        global_resources_recovery_enable(selection->count != 0);
        if (reload) {
            global_resources_recovery_ready();
        }
        result = 1;
        stage = "installed";
    release:
        if (runtime) {
            pack_stack_runtime_close(runtime);
        }
    }
done:
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
    if (!result) {
        global_resources_recovery_ready();
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("global_install", stage, compiled, result));
    return result;
}

int global_resources_startup(void *game) {
    if (owner == game) {
        return 1;
    }
    if (!active) {
        active = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*active)));
    }
    if (!active) {
        return 0;
    }
    zero(active, sizeof(*active));
    owner = game;
    int loaded = pack_selection_load(directory, filename, active);
    if (loaded < 0) {
        zero(active, sizeof(*active));
    }
    if (!active->count) {
        if (!pack_extensions_active()) {
            return 1;
        }
        return pack_catalogue_refresh(game) && install(game, active, 0);
    }
    if (global_resources_recovery_pending()) {
        zero(active, sizeof(*active));
        if (!pack_selection_save(directory, filename, active)) {
            return 0;
        }
        global_resources_recovery_reset();
        return !pack_extensions_active() || install(game, active, 0);
    }
    if (!global_resources_recovery_begin() || !pack_catalogue_refresh(game)) {
        return 0;
    }
    u32 kept = 0;
    for (u32 i = 0; i < active->count; i++) {
        if (pack_catalogue_find(&active->packs[i])) {
            active->packs[kept++] = active->packs[i];
        }
    }
    active->count = kept;
    if ((kept || pack_extensions_active()) && !install(game, active, 0)) {
        zero(active, sizeof(*active));
        pack_selection_save(directory, filename, active);
        return 0;
    }
    return 1;
}

int global_resources_edit(void *game, WorldPackSelection *selection) {
    if (!game || !selection || !global_resources_startup(game) || !pack_catalogue_refresh(game)) {
        return 0;
    }
    *selection = *active;
    return 1;
}

int global_resources_commit(void *game, const WorldPackSelection *selection) {
    if (!active || owner != game || !selection) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("global_commit", "owner_failed", directory, 0));
        return 0;
    }
    if (equal(active, selection)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("global_commit", "unchanged", directory, 1));
        return 1;
    }
    if (!install(game, selection, 1)) {
        return 0;
    }
    if (!wt_fs_mkdirs(directory) || !pack_selection_save(directory, filename, selection)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("global_commit", "save_failed", directory, 0));
        install(game, active, 1);
        return 0;
    }
    *active = *selection;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("global_commit", "committed", directory, 1));
    return 1;
}

int global_resources_restore(void *game) {
    if (!active || owner != game || (!active->count && !pack_extensions_active())) {
        return 1;
    }
    if (!compiled[0] || !server_pack_resources_activate(compiled)) {
        return 0;
    }
    return 1;
}
