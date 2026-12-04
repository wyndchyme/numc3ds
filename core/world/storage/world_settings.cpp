#include "game_views.h"
#include "world_settings.h"
#include "level_metadata.h"
#include "level_storage_version.h"
#include "../../rt.h"
#include "storage_views.h"

enum {
    LEVEL_DATA_THEME = 0xE8,
    LEVEL_SETTINGS_COMMANDS_ENABLED = 0x24,
    LEVEL_SETTINGS_DAY_CYCLE_STOP = 0x15,
    LEVEL_DATA_DAY_CYCLE_STOP = 0xD4,
};

enum {
    LEVEL_STORAGE_VTBL_GET_LEVEL_DATA = 5,
};

void world_settings_apply_pack_theme(void *data, unsigned theme) {
    /* LevelData's PackID NBT field, shared by native read and write paths */
    *reinterpret_cast<u32 *>(static_cast<u8 *>(data) + LEVEL_DATA_THEME) = theme;
}

void world_settings_apply_creation_cheats(void *settings, int enabled) {
    *(static_cast<u8 *>(settings) + LEVEL_SETTINGS_COMMANDS_ENABLED) = enabled != 0;
    if (enabled) {
        *(static_cast<u8 *>(settings) + LEVEL_SETTINGS_DAY_CYCLE_STOP) = 1;
    }
}

int world_settings_save_cheats(void *game, const char *world_id, int enabled, int *achievements_disabled) {
    void *client = game ? reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game) : nullptr;
    void *owner = client
                      ? *reinterpret_cast<void **>(static_cast<u8 *>(client) + SEAM_ClientInstance_storageOwnerOffset)
                      : nullptr;
    void *source =
        owner ? *reinterpret_cast<void **>(static_cast<u8 *>(owner) + SEAM_StorageOwner_levelStorageOffset) : nullptr;
    void **vtable = source ? *static_cast<void ***>(source) : nullptr;
    u32 data[SEAM_LevelData_size / sizeof(u32)];
    u32 identifier = 0;
    u32 root = 0;
    u32 path = 0;
    u32 scratch = 0;
    int success = 0;
    if (!vtable || !vtable[LEVEL_STORAGE_VTBL_GET_LEVEL_DATA] || !world_id || !*world_id) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&identifier, world_id, &scratch);
    reinterpret_cast<void (*)(void *, void *, const void *)>(vtable[LEVEL_STORAGE_VTBL_GET_LEVEL_DATA])(data, source,
                                                                                                        &identifier);
    u32 version = reinterpret_cast<LevelDataView *>(data)->file_version;
    if (version != 0 && version <= LEVEL_STORAGE_SUPPORTED_VERSION) {
        *(reinterpret_cast<u8 *>(data) + SEAM_LevelData_commandsEnabledOffset) = enabled != 0;
        if (enabled) {
            reinterpret_cast<ThisFn>(SEAM_LevelData_disableAchievements)(data);
        } else {
            *reinterpret_cast<int *>(reinterpret_cast<u8 *>(data) + LEVEL_DATA_DAY_CYCLE_STOP) = -1;
        }
        reinterpret_cast<void (*)(void *, void *)>(SEAM_StoragePaths_getWorldsDirectory)(
            &root, static_cast<LevelStorageView *>(source)->paths);
        reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_gstd_string_operatorPlusString)(
            &path, &root, &identifier);
        success = level_metadata_commit(&path, data);
        if (success && achievements_disabled) {
            *achievements_disabled =
                reinterpret_cast<int (*)(void *)>(SEAM_LevelData_achievementsWillBeDisabledOnLoad)(data) != 0;
        }
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&path);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&root);
    }
    reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&identifier);
    return success;
}
