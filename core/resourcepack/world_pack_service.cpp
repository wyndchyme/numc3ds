#include "ui/framework/ui_types.h"
#include "../../diagnostics/messages.h"
#include "../../diagnostics/resourcepack/application_trace.h"
#include "world_pack_service.h"
#include "host_pack_archives.h"
#include "world_pack_activation.h"
#include "behavior_pack_service.h"
#include "behavior_pack_runtime.h"
#include "resource_pack_types.h"
#include "resource_pack_service.h"
#include "pack_stack_runtime.h"
#include "pack_repository.h"
#include "server_pack_resources.h"
#include "pack_catalogue.h"
#include "../state.h"
#include "../hook_manager.h"
#include "../world_transfer/world_transfer_service.h"
#include "../world/storage/world_settings.h"

enum {
    PACK_CAROUSEL_SELECTION = 0xEC,
};

struct WorldPackService {
    WorldPackSelection editing;
    WorldPackSelection creation;
    char edit_world[WT_FS_MAX_PATH];
    char loaded_world[WT_FS_MAX_PATH];
    char embedded_world[WT_FS_MAX_PATH];
    void *embedded[NUMC3DS_MAX_RESOURCE_PACKS];
    u32 embedded_count;
    void *game;
    int armed;
    int active;
    int required;
};

constinit static WorldPackService *service{};
constinit static NuMC3DS_Hook storage_hook{}, theme_hook{};

static int initialize(void *game) {
    if (!service) {
        service = static_cast<WorldPackService *>(s->host.heap_alloc(sizeof(*service)));
        if (!service) {
            return 0;
        }
        zero(service, sizeof(*service));
    }
    service->game = game;
    return 1;
}

void world_pack_service_bind_game(void *game) {
    initialize(game);
}

static void release_embedded() {
    if (!service) {
        return;
    }
    void *repository = pack_catalogue_repository();
    for (u32 i = 0; i < service->embedded_count; i++) {
        pack_repository_unregister(repository, service->embedded[i]);
    }
    service->embedded_count = 0;
    service->embedded_world[0] = 0;
}

static int load_embedded(void *game, const char *world) {
    if (streq(service->embedded_world, world ? world : "")) {
        return 1;
    }
    int changed = service->embedded_count != 0;
    release_embedded();
    if (!world || !*world) {
        return !changed || pack_catalogue_refresh(game);
    }
    static const char *const folders[] = {"resource_packs", "behavior_packs"};
    for (u32 folder = 0; folder < sizeof(folders) / sizeof(folders[0]); folder++) {
        char root[WT_FS_MAX_PATH];
        if (!wt_fs_join(root, sizeof(root), world, folders[folder])) {
            return 0;
        }
        if (wt_fs_exists(root, nullptr)) {
            WtFsDirectory directory;
            WtFsDirectoryEntry batch[WT_FS_DIRECTORY_BATCH];
            int count;
            if (!wt_fs_open_directory(root, &directory)) {
                return 0;
            }
            int success = 1;
            while (success) {
                if (!wt_fs_read_directory(&directory, batch, WT_FS_DIRECTORY_BATCH, &count)) {
                    success = 0;
                    break;
                }
                if (!count) {
                    break;
                }
                for (int i = 0; success && i < count; i++) {
                    char name[WT_FS_MAX_PATH], path[WT_FS_MAX_PATH];
                    if (!wt_fs_entry_is_directory(&batch[i])) {
                        continue;
                    }
                    success = service->embedded_count < NUMC3DS_MAX_RESOURCE_PACKS &&
                              wt_fs_entry_name_utf8(&batch[i], name, sizeof(name)) && wt_fs_validate_relative(name) &&
                              wt_fs_join(path, sizeof(path), root, name);
                    if (!success) {
                        break;
                    }
                    void *pack = pack_repository_register_directory(pack_catalogue_repository(), path, 1);
                    if (!pack) {
                        success = 0;
                        break;
                    }
                    service->embedded[service->embedded_count++] = pack;
                    changed = 1;
                }
            }
            wt_fs_close_directory(&directory);
            if (!success) {
                release_embedded();
                return 0;
            }
        }
    }
    wt_fs_copy_text(service->embedded_world, sizeof(service->embedded_world), world);
    return !changed || pack_catalogue_refresh(game);
}

int world_pack_service_preload(void *game) {
    if (!initialize(game)) {
        return 0;
    }
    static const char root[] = "extdata:/minecraftWorlds";
    WtFsDirectory directory;
    if (!wt_fs_open_directory(root, &directory)) {
        return !wt_fs_exists(root, nullptr);
    }
    WtFsDirectoryEntry *entries =
        static_cast<WtFsDirectoryEntry *>(s->host.heap_alloc(sizeof(*entries) * WT_FS_DIRECTORY_BATCH));
    WorldPackSelection *selection = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*selection)));
    int result = entries && selection;
    int count;
    while (result) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            result = 0;
            break;
        }
        if (!count) {
            break;
        }
        for (int i = 0; i < count; i++) {
            char name[WT_FS_MAX_PATH], world[WT_FS_MAX_PATH];
            if (!wt_fs_entry_is_directory(&entries[i])) {
                continue;
            }
            if (!wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) || !wt_fs_validate_relative(name) ||
                !wt_fs_join(world, sizeof(world), root, name)) {
                result = 0;
                break;
            }
            int loaded = world_pack_selection_load(world, selection);
            if (loaded < 0 || (loaded && selection->count &&
                               (!load_embedded(game, world) || !world_pack_activation_prepare(game, selection)))) {
                result = 0;
                break;
            }
        }
    }
    if (selection) {
        s->host.heap_free(selection);
    }
    if (entries) {
        s->host.heap_free(entries);
    }
    wt_fs_close_directory(&directory);
    if (!load_embedded(game, "")) {
        result = 0;
    }
    return result;
}

int world_pack_service_edit(void *game, const char *world, int legacy_index) {
    if (!initialize(game) || !load_embedded(game, world) || !behavior_pack_service_edit(world)) {
        return 0;
    }
    wt_fs_copy_text(service->edit_world, sizeof(service->edit_world), world ? world : "");
    zero(&service->editing, sizeof(service->editing));
    int loaded = world && *world ? world_pack_selection_load(world, &service->editing) : 0;
    if (loaded < 0) {
        return 0;
    }
    if (!loaded && legacy_index > 0) {
        const PackCatalogueEntry *legacy = pack_catalogue_builtin(legacy_index);
        if (!legacy && legacy_index >= 10) {
            CustomResourcePackEntry *custom = resource_pack_service_get_entry(legacy_index - 10);
            if (custom) {
                legacy = pack_catalogue_pack(custom->pack_instance);
            }
        }
        if (legacy) {
            world_pack_selection_add(&service->editing, &legacy->identity);
            service->editing.required = legacy_index == 5 || legacy_index == 8;
        }
    }
    return 1;
}

WorldPackSelection *world_pack_service_selection() {
    return service ? &service->editing : nullptr;
}

int world_pack_service_commit(void *screen) {
    if (!service) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("world_commit", "service_absent", "", 0));
        return 0;
    }
    if (service->edit_world[0] && !world_pack_selection_save(service->edit_world, &service->editing)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_pack_application_stage("world_commit", "save_failed", service->edit_world, 0));
        return 0;
    }
    int legacy = world_pack_selection_native_index(&service->editing);
    if (screen) {
        void *carousel = static_cast<UiWorldSettingsScreenView *>(screen)->pack_carousel;
        if (carousel) {
            *reinterpret_cast<int *>(static_cast<u8 *>(carousel) + PACK_CAROUSEL_SELECTION) = legacy;
        }
        reinterpret_cast<void (*)(void *, int, int)>(SEAM_WorldSettingsScreen_updateTexturePack)(screen, legacy, 0);
    }
    world_transfer_summary_invalidate();
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, diagnostic_pack_application_selection("world_commit", service->edit_world, &service->editing, 1));
    return 1;
}

int world_pack_service_prepare_export(const char *world) {
    if (!service || !streq(world, service->edit_world)) {
        return 1;
    }
    return world_pack_selection_save(world, &service->editing) && behavior_pack_service_commit();
}

void world_pack_service_arm_creation() {
    behavior_pack_service_arm_creation();
    if (service && !service->edit_world[0]) {
        service->creation = service->editing;
        service->armed = 1;
    }
}

static void on_create_storage(void *out, void *source, void *identifier, void *settings) {
    reinterpret_cast<void (*)(void *, void *, void *, void *)>(storage_hook.trampoline)(out, source, identifier,
                                                                                        settings);
    if (!service || !identifier || !*static_cast<void **>(out)) {
        return;
    }
    const char *id = *static_cast<const char **>(identifier);
    if (!id || !wt_fs_validate_relative(id) ||
        !wt_fs_join(service->loaded_world, sizeof(service->loaded_world), "extdata:/minecraftWorlds", id)) {
        return;
    }
    if (service->armed) {
        service->armed = 0;
        if (!world_pack_selection_save(service->loaded_world, &service->creation)) {
            diagnostic_message(DIAGNOSTIC_WORLD_PACK_SAVE_FAILED);
        }
    }
    if (!behavior_pack_service_created(service->loaded_world)) {
        diagnostic_message(DIAGNOSTIC_WORLD_PACK_SAVE_FAILED);
    }
}

/* worlds saved before pack selections existed have no packs.json, Give them the
   selection a new world would have: the built-in pack behind their saved PackID
   theme, or none for the base theme */
static int migrate_legacy_selection(const char *world, u32 theme, WorldPackSelection *selection) {
    zero(selection, sizeof(*selection));
    for (int index = 1; index < PACK_BUILTIN_THEME_COUNT; index++) {
        const PackCatalogueEntry *builtin = pack_catalogue_builtin(index);
        if (builtin && pack_catalogue_builtin_theme(index) == theme) {
            selection->packs[selection->count++] = builtin->identity;
            break;
        }
    }
    if (!world_pack_selection_save(world, selection)) {
        diagnostic_message(DIAGNOSTIC_WORLD_PACK_MIGRATION_FAILED);
        return 0;
    }
    return 1;
}

static void on_select_theme(void *level, u32 theme) {
    if (!service || !service->loaded_world[0]) {
        reinterpret_cast<void (*)(void *, u32)>(theme_hook.trampoline)(level, theme);
        if (service && service->game) {
            behavior_pack_runtime_load(service->game, level);
        }
        return;
    }
    host_pack_archives_release();
    server_pack_resources_deactivate();
    WorldPackSelection *selection = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*selection)));
    int loaded = selection ? world_pack_selection_load(service->loaded_world, selection) : -1;
    if (loaded == 0 && migrate_legacy_selection(service->loaded_world, theme, selection)) {
        loaded = 1;
    }
    int armed = 0;
    const char *stage = "selection_load";
    if (loaded == 1) {
        stage = "embedded_load";
        if (load_embedded(service->game, service->loaded_world)) {
            stage = "behavior_apply";
            if (behavior_pack_service_apply(service->game, service->loaded_world, selection)) {
                stage = "activation_begin";
                armed = world_pack_activation_begin(service->game, selection);
            }
        }
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_application_stage("world_load", stage, service->loaded_world, armed));
    if (armed) {
        /* the ordered JSON stack is authoritative, PackID sets the native atlas/geometry baseline and is serialized
           with the next world save */
        theme = pack_catalogue_builtin_theme(world_pack_selection_native_index(selection));
        world_settings_apply_pack_theme(static_cast<u8 *>(level) + SEAM_Level_levelDataOffset, theme);
    }
    reinterpret_cast<void (*)(void *, u32)>(theme_hook.trampoline)(level, theme);
    service->active = armed && world_pack_activation_end();
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_application_stage("world_load", "finished",
                                                                          service->loaded_world, service->active));
    if (service->active) {
        behavior_pack_runtime_load(service->game, level);
    }
    service->required = service->active && selection->required;
    if (loaded != 0 && !service->active) {
        diagnostic_message(DIAGNOSTIC_WORLD_RESOURCE_PACK_PREPARATION_FAILED);
    }
    if (selection) {
        s->host.heap_free(selection);
    }
}

void world_pack_service_leave(void *game) {
    if (!service) {
        return;
    }
    if (service->active) {
        server_pack_resources_deactivate();
    }
    host_pack_archives_release();
    behavior_pack_service_leave(game);
    behavior_pack_runtime_restore(game);
    service->active = 0;
    service->required = 0;
    service->loaded_world[0] = 0;
    release_embedded();
    pack_catalogue_refresh(game);
}

int world_pack_service_required() {
    return service && service->active && service->required;
}
int world_pack_service_has_stack() {
    return service && service->active;
}

int world_pack_service_install() {
    if (world_pack_activation_install()) {
        return -1;
    }
    storage_hook.target = SEAM_ExternalFileLevelStorageSource_createLevelStorage;
    storage_hook.replacement = reinterpret_cast<u32>(on_create_storage);
    storage_hook.expected[0] = 0xE92D40F0u;
    storage_hook.expected[1] = 0xE24DD00Cu;
    if (s->host.install_hook(&storage_hook)) {
        return -1;
    }
    theme_hook.target = SEAM_Level_selectThemeResourcePack;
    theme_hook.replacement = reinterpret_cast<u32>(on_select_theme);
    theme_hook.expected[0] = 0xE92D4FF0u;
    theme_hook.expected[1] = 0xE24DD03Cu;
    return s->host.install_hook(&theme_hook);
}
