#include "behavior_pack_service.h"
#include "pack_repository.h"
#include "pack_stack_runtime.h"
#include "resource_pack_manager_view.h"
#include "../game_views.h"
#include "../state.h"
#include "../../diagnostics/resourcepack/application_trace.h"

static const char packs_root[] = "sdmc:/Minecraft 3DS/BehaviorPacks";
static const char selection_file[] = "behave.json";
constinit static void *registered_repository{};
constinit static int active{};
constinit static void *active_stack{};
constinit static void *resource_stack{};

struct BehaviorPackEditing {
    WorldPackSelection editing;
    WorldPackSelection creation;
    char world[WT_FS_MAX_PATH];
    int armed;
};
constinit static BehaviorPackEditing *editing{};

void behavior_pack_service_discover(void *repository) {
    if (!repository || repository == registered_repository || !wt_fs_mount_sdmc() || !wt_fs_mkdirs(packs_root)) {
        return;
    }
    WtFsDirectory directory;
    if (!wt_fs_open_directory(packs_root, &directory)) {
        return;
    }
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    while (wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count) && count) {
        for (int i = 0; i < count; i++) {
            char name[WT_FS_MAX_PATH], path[WT_FS_MAX_PATH];
            if (wt_fs_entry_is_directory(&entries[i]) && wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) &&
                wt_fs_join(path, sizeof(path), packs_root, name)) {
                pack_repository_register_directory(repository, path, 0);
            }
        }
    }
    wt_fs_close_directory(&directory);
    registered_repository = repository;
}

int behavior_pack_selection_load(const char *world, WorldPackSelection *selection) {
    return pack_selection_load(world, selection_file, selection);
}

int behavior_pack_service_edit(const char *world) {
    if (!editing) {
        editing = static_cast<BehaviorPackEditing *>(s->host.heap_alloc(sizeof(*editing)));
        if (!editing) {
            return 0;
        }
        zero(editing, sizeof(*editing));
    }
    wt_fs_copy_text(editing->world, sizeof(editing->world), world ? world : "");
    zero(&editing->editing, sizeof(editing->editing));
    return !world || !*world || behavior_pack_selection_load(world, &editing->editing) >= 0;
}

WorldPackSelection *behavior_pack_service_selection() {
    return editing ? &editing->editing : nullptr;
}

int behavior_pack_service_editing_world() {
    return editing && editing->world[0];
}

int behavior_pack_service_commit() {
    int result =
        editing && (!editing->world[0] || pack_selection_save(editing->world, selection_file, &editing->editing));
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_commit", "finished",
                                                                          editing ? editing->world : "", result));
    return result;
}

void behavior_pack_service_arm_creation() {
    if (editing && !editing->world[0]) {
        editing->creation = editing->editing;
        editing->armed = 1;
    }
}

int behavior_pack_service_created(const char *world) {
    if (!editing || !editing->armed) {
        return 1;
    }
    editing->armed = 0;
    return pack_selection_save(world, selection_file, &editing->creation);
}

static void *client_manager(void *game) {
    void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
    MinecraftView *minecraft =
        static_cast<MinecraftView *>(client ? static_cast<ClientInstanceView *>(client)->storage_owner : nullptr);
    return minecraft ? minecraft->client_pack_manager : nullptr;
}

int behavior_pack_service_apply(void *game, const char *world, const WorldPackSelection *resources) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_apply", "begin", world, 0));
    WorldPackSelection *selection = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*selection)));
    if (!selection) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("behavior_apply", "allocation_failed", world, 0));
        return 0;
    }
    int loaded = behavior_pack_selection_load(world, selection);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_application_selection("behavior_apply", world, selection, loaded));
    if (loaded >= 0 && !selection->count && !resources->count) {
        s->host.heap_free(selection);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_apply", "empty", world, 1));
        return 1;
    }
    int missing = 0;
    void *behaviors = loaded >= 0 ? world_pack_selection_stack(selection, &missing) : nullptr;
    void *textures = world_pack_selection_stack(resources, nullptr);
    void *stack =
        behaviors && textures ? pack_stack_native_combine(pack_catalogue_repository(), behaviors, textures) : nullptr;
    int result = stack && !missing;
    s->host.heap_free(selection);
    void *data = pack_stack_native_create(pack_catalogue_repository(), nullptr, 0);
    void *resolved_resources = pack_stack_native_create(pack_catalogue_repository(), nullptr, 0);
    void *client_data = nullptr;
    if (result && data && resolved_resources) {
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_ResourcePackStack_getSplitStacks)(
            stack, resolved_resources, data);
        client_data = pack_stack_native_combine(pack_catalogue_repository(), data, nullptr);
        if (!client_data) {
            result = 0;
            goto cleanup;
        }
        const WorldPackStackEntry *entries;
        active = world_pack_stack_entries(data, &entries) != 0;
        if (active) {
            void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
            resource_pack_manager_set_group(manager, &data, RESOURCE_PACK_GROUP_BEHAVIOR, 1, 1);
            manager = client_manager(game);
            if (manager) {
                resource_pack_manager_set_group(manager, &client_data, RESOURCE_PACK_GROUP_BEHAVIOR, 1, 1);
            }
        }
    } else {
        result = 0;
    }
    if (result) {
        pack_stack_native_destroy(&active_stack);
        active_stack = stack;
        stack = nullptr;
        pack_stack_native_destroy(&resource_stack);
        resource_stack = resolved_resources;
        resolved_resources = nullptr;
    }
cleanup:
    pack_stack_native_destroy(&client_data);
    pack_stack_native_destroy(&resolved_resources);
    pack_stack_native_destroy(&data);
    pack_stack_native_destroy(&stack);
    pack_stack_native_destroy(&textures);
    pack_stack_native_destroy(&behaviors);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("behavior_apply", "finished", world, result));
    return result;
}

void *behavior_pack_service_stack() {
    return active_stack;
}

void *behavior_pack_service_resources() {
    return resource_stack;
}

void behavior_pack_service_leave(void *game) {
    pack_stack_native_destroy(&active_stack);
    pack_stack_native_destroy(&resource_stack);
    if (!active) {
        return;
    }
    void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    resource_pack_manager_reset_group(manager, RESOURCE_PACK_GROUP_BEHAVIOR, 1);
    manager = client_manager(game);
    if (manager) {
        resource_pack_manager_reset_group(manager, RESOURCE_PACK_GROUP_BEHAVIOR, 1);
    }
    active = 0;
}
