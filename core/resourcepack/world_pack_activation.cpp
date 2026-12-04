#include "world_pack_activation.h"
#include "ui/framework/ui_pack_colors.h"

#include "pack_extensions.h"
#include "../external_loader.h"
#include "host_pack_archives.h"
#include "behavior_pack_service.h"
#include "pack_stack_runtime.h"
#include "pack_native_atlas.h"
#include "resource_pack_manager_view.h"
#include "server_pack_resources.h"
#include "pack_work.h"
#include "../state.h"
#include "../hook_manager.h"
#include "../../diagnostics/resourcepack/application_trace.h"

enum {
    PACK_PREPARED = 16,
};

constinit static NuMC3DS_Hook set_stack_hook{}, rebuild_hook{};
constinit static void *target_manager{}, *pending_stack{};
constinit static int compile_stack{}, applied{};

static int needs_compiled_resources(void *manager, void *world_stack) {
    const WorldPackStackEntry *entries;
    return pack_extensions_active() || world_pack_stack_entries(world_stack, &entries) != 0 ||
           world_pack_stack_entries(resource_pack_manager_view(manager)->stacks[RESOURCE_PACK_STACK_GLOBAL],
                                    &entries) != 0;
}

static int prepare_stack_inputs(void *stack) {
    const WorldPackStackEntry *entries;
    u32 count = world_pack_stack_entries(stack, &entries);
    for (u32 i = 0; i < count; i++) {
        if (!*(static_cast<u8 *>(entries[i].pack) + PACK_PREPARED) &&
            !server_pack_resources_prepare_native(entries[i].pack)) {
            return 0;
        }
    }
    return 1;
}

static int prepare_stack_outputs(PackStackRuntime *runtime) {
    int result;
    while (!(result = pack_stack_runtime_step(runtime))) {
        pack_work_sleep();
    }
    return result == 1;
}

int world_pack_activation_prepare(void *game, const WorldPackSelection *selection) {
    if (!game || !selection) {
        return 1;
    }
    void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    if (!manager) {
        return 0;
    }
    if (!selection->count && !needs_compiled_resources(manager, nullptr)) {
        return 1;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_selection("world_prepare", "", selection, 0));
    int missing = 0;
    int result = 1;
    void *stack = world_pack_selection_stack(selection, &missing);
    int theme = world_pack_selection_native_index(selection);
    const PackCatalogueEntry *builtin = pack_catalogue_builtin(theme);
    void *native_theme =
        builtin ? pack_stack_native_create(pack_catalogue_repository(), static_cast<void *const *>(&builtin->pack), 1)
                : nullptr;
    PackStackRuntime *runtime = nullptr;
    if (!stack || missing || !manager || !prepare_stack_inputs(stack)) {
        result = -1;
    } else if (!pack_native_atlas_matches(manager, stack, native_theme)) {
        /* Level::selectThemeResourcePack adds the base hash for every theme
           except the base theme itself, without changing the source packs */
        u32 geometry = pack_catalogue_builtin_theme(theme);
        if (theme) {
            geometry += pack_catalogue_builtin_theme(0);
        }
        runtime = pack_stack_runtime_begin_geometry(manager, stack, nullptr, geometry);
        if (!runtime) {
            result = -1;
        }
        if (runtime) {
            result = prepare_stack_outputs(runtime) ? 1 : -1;
        }
    }
    if (runtime) {
        pack_stack_runtime_close(runtime);
    }
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&native_theme);
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&stack);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("world_prepare", "finished", "", result));
    return result == 1;
}

int world_pack_activation_begin(void *game, const WorldPackSelection *selection) {
    if (target_manager || pending_stack || !game || !selection) {
        return 0;
    }
    void *resources = behavior_pack_service_resources();
    pending_stack = resources ? pack_stack_native_combine(pack_catalogue_repository(), resources, nullptr)
                              : world_pack_selection_stack(selection, nullptr);
    if (!pending_stack) {
        return 0;
    }
    target_manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    applied = 0;
    if (!target_manager) {
        world_pack_activation_end();
        return 0;
    }
    compile_stack = needs_compiled_resources(target_manager, pending_stack);
    return 1;
}

int world_pack_activation_end() {
    int result = applied;
    target_manager = nullptr;
    reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&pending_stack);
    compile_stack = applied = 0;
    return result;
}

static int apply_pending(void *manager, void *native_theme) {
    PackStackRuntime *runtime = nullptr;
    int result = 1;
    const char *stage = "native_atlas";
    /* the native theme has selected its geometry hash here, install the final
       stack before its item-graphics reload and UV-cache invalidation */
    if (compile_stack && !pack_native_atlas_matches(manager, pending_stack, native_theme)) {
        stage = "compile_stack";
        runtime = pack_stack_runtime_begin(manager, pending_stack, nullptr);
        if (!runtime) {
            result = -1;
        }
        while (runtime && !((result = pack_stack_runtime_step(runtime)))) {
            pack_work_sleep();
        }
        if (result == 1 && !server_pack_resources_activate(pack_stack_runtime_path(runtime))) {
            stage = "activate_compiled";
            result = -1;
        }
    }
    if (result == 1 && !host_pack_archives_prepare(pending_stack, behavior_pack_service_stack())) {
        stage = "host_archives";
        result = -1;
    }
    if (result == 1) {
        target_manager = nullptr;
        reinterpret_cast<void (*)(void *, void **, int, int, int)>(set_stack_hook.trampoline)(manager, &pending_stack,
                                                                                              1, 1, 1);
        ui_pack_colors_reload(manager);
        applied = 1;
        stage = "installed";
    } else {
        target_manager = nullptr;
        server_pack_resources_deactivate();
        if (pack_extensions_active()) {
            external_loader_failed();
        }
    }
    if (runtime) {
        pack_stack_runtime_close(runtime);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("world_apply", stage, "", applied));
    return applied;
}

static void on_set_stack(void *manager, void **stack, int category, int reload, int deduplicate) {
    if (category == 0 && pack_extensions_active() && pack_extensions_ready()) {
        void *priority = pack_extensions_priority(stack ? *stack : nullptr);
        /* preparation itself installs the first stack before publishing ownership */
        if (priority) {
            reinterpret_cast<void (*)(void *, void **, int, int, int)>(set_stack_hook.trampoline)(
                manager, &priority, category, reload, deduplicate);
            ui_pack_colors_reload(manager);
            reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy)(&priority);
            return;
        }
        external_loader_failed();
        return;
    }
    if (manager == target_manager && category == 1 && apply_pending(manager, stack ? *stack : nullptr)) {
        return;
    }
    reinterpret_cast<void (*)(void *, void **, int, int, int)>(set_stack_hook.trampoline)(manager, stack, category,
                                                                                          reload, deduplicate);
    ui_pack_colors_reload(manager);
}

static void on_rebuild(void *manager, int category, int reload) {
    if (manager == target_manager && category == 1 && apply_pending(manager, nullptr)) {
        return;
    }
    reinterpret_cast<void (*)(void *, int, int)>(rebuild_hook.trampoline)(manager, category, reload);
    ui_pack_colors_reload(manager);
}

int world_pack_activation_install() {
    int result = hook_install_pair(&set_stack_hook, SEAM_ResourcePackManager_setPackStack, on_set_stack, 0xE92D4FFFu,
                                   0xE24DD004u);
    if (result) {
        return result;
    }
    return hook_install_pair(&rebuild_hook, SEAM_ResourcePackManager_rebuildPackGroup, on_rebuild, 0xE92D4070u,
                             0xE3510005u);
}
