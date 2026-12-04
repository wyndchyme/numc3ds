#include "game_views.h"
#include "level_storage_version.h"
#include "level_metadata.h"
#include "../../rt.h"
#include "../../hook_manager.h"

enum {
    LEVEL_STORAGE_VTBL_GET_LEVEL_DATA = 5,
};

using CheckCompatibilityFn = int (*)(void *, const void *);
using GetLevelDataFn = void (*)(void *, void *, const void *);
using DisconnectScreenFn = void (*)(void *, const void *, const void *, const void *);

constinit static NuMC3DS_Hook compatibility_hook{};

static int refuse_world(void *game, const char *reason) {
    u32 title = 0;
    u32 message = 0;
    u32 parameter = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&title, "disconnectionScreen.cantConnect", &scratch);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&message, reason, &scratch);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&parameter, "", &scratch);
    reinterpret_cast<DisconnectScreenFn>(SEAM_ScreenChooser_setDisconnectScreen)(
        static_cast<MinecraftGameView *>(game)->screen_chooser, &title, &message, &parameter);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&parameter);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&message);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&title);
    return 0;
}

int level_storage_check_compatibility(void *loader, const void *summary) {
    if (!reinterpret_cast<CheckCompatibilityFn>(compatibility_hook.trampoline)(loader, summary)) {
        return 0;
    }

    void *game = *static_cast<void **>(loader);
    void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
    void *owner = client
                      ? *reinterpret_cast<void **>(static_cast<u8 *>(client) + SEAM_ClientInstance_storageOwnerOffset)
                      : nullptr;
    void *storage =
        owner ? *reinterpret_cast<void **>(static_cast<u8 *>(owner) + SEAM_StorageOwner_levelStorageOffset) : nullptr;
    void **vtable = storage ? *static_cast<void ***>(storage) : nullptr;
    if (!vtable || !vtable[LEVEL_STORAGE_VTBL_GET_LEVEL_DATA]) {
        return refuse_world(game, "disconnectionScreen.cantConnect");
    }

    u32 level_data[SEAM_LevelData_size / sizeof(u32)];
    u32 identifier = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&identifier, static_cast<const char *>(summary), &scratch);
    /* the return-by-value factory constructs LevelData in the caller's output buffer */
    reinterpret_cast<GetLevelDataFn>(vtable[LEVEL_STORAGE_VTBL_GET_LEVEL_DATA])(level_data, storage, &identifier);
    u32 version = reinterpret_cast<LevelDataView *>(level_data)->file_version;
    reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(level_data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&identifier);
    if (version == LEVEL_METADATA_INVALID_VERSION) {
        return refuse_world(game, "disconnectionScreen.cantConnect");
    }
    if (version > LEVEL_STORAGE_SUPPORTED_VERSION) {
        return refuse_world(game, "disconnectionScreen.futureVersion");
    }
    return 1;
}

int level_storage_version_install_hooks() {
    return hook_install_pair(&compatibility_hook, SEAM_LevelLoader_checkLevelCompatibility,
                             level_storage_check_compatibility, 0xE92D40F0u, 0xE1A04000u);
}
