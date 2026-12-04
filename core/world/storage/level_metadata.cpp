#include "game_views.h"
#include "level_metadata.h"
#include "level_storage_version.h"
#include "../../rt.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/world_save_decisions.h"

enum { LEVEL_METADATA_FILE_VERSION_MAX = LEVEL_STORAGE_SUPPORTED_VERSION };

constinit static NuMC3DS_Hook metadata_read_hook{}, legacy_read_hook{}, file_version_hook{}, commit_hook{},
    write_hook{};
constinit static int write_succeeded{};

int level_metadata_read(void *path, void *data) {
    u32 *version = &static_cast<LevelDataView *>(data)->file_version;
    *version = LEVEL_METADATA_INVALID_VERSION;
    int result = reinterpret_cast<int (*)(void *, void *)>(metadata_read_hook.trampoline)(path, data);
    int valid = result && *version != 0 && *version != LEVEL_METADATA_INVALID_VERSION;
    save_decision_metadata_read(*static_cast<const char *const *>(path), result, *version, valid);
    if (!valid) {
        *version = LEVEL_METADATA_INVALID_VERSION;
        return 0;
    }
    return 1;
}

static int commit_version(void *path, void *data, u32 target_version) {
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexLock)(reinterpret_cast<void *>(SEAM_LevelMetadata_lock));
    u32 *version = &static_cast<LevelDataView *>(data)->file_version;
    u32 previous = *version;
    *version = target_version;
    write_succeeded = 0;
    reinterpret_cast<void (*)(void *, void *)>(commit_hook.trampoline)(path, data);
    u32 operation_state = static_cast<u32>((reinterpret_cast<int (*)(void *)>(SEAM_FileManager_getOperationState))(
        *reinterpret_cast<void **>(SEAM_FileManager_singleton)));
    int success = write_succeeded && !operation_state;
    save_decision_metadata_commit(*static_cast<const char *const *>(path), previous, write_succeeded, operation_state);
    if (!success) {
        *version = previous;
    }
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexUnlock)(reinterpret_cast<void *>(SEAM_LevelMetadata_lock));
    return success;
}

int level_metadata_commit(void *path, void *data) {
    return commit_version(path, data, LEVEL_STORAGE_SUPPORTED_VERSION);
}

int level_metadata_save_backup_name(void *path, void *data) {
    return commit_version(path, data, static_cast<LevelDataView *>(data)->file_version);
}

static int on_write(void *path, void *data) {
    int result = reinterpret_cast<int (*)(void *, void *)>(write_hook.trampoline)(path, data);
    write_succeeded = result;
    return result;
}

static void on_commit(void *path, void *data) {
    (void)level_metadata_commit(path, data);
}

int level_metadata_legacy_valid(const u32 *stream) {
    if (!stream || !stream[3] || stream[2] > stream[0] || stream[0] - stream[2] < 210u) {
        return 0;
    }
    /* BitStream read operations use these four fields, the original storage stays with the caller */
    u32 probe[4] = {stream[0], stream[1], stream[2] + 192u, stream[3]};
    u16 length = 0;
    if (!reinterpret_cast<int (*)(void *, void *, u32, int)>(SEAM_RakNet_BitStream_readBits)(probe, &length, 16, 1)) {
        return 0;
    }
    if (!reinterpret_cast<int (*)()>(SEAM_RakNet_BitStream_isNetworkOrderInternal)()) {
        u16 native_length;
        reinterpret_cast<void (*)(const void *, void *, u32)>(SEAM_RakNet_BitStream_reverseBytes)(&length,
                                                                                                  &native_length, 2);
        length = native_length;
    }
    u32 position = probe[2];
    if (length != 0) {
        if (position > static_cast<u32>(-1) - 7u) {
            return 0;
        }
        position = (position + 7u) & ~7u;
    }
    return position <= probe[0] && static_cast<u32>(length) * 8u + 2u <= probe[0] - position;
}

void level_metadata_read_legacy(void *data, void *stream, u32 version) {
    if (!level_metadata_legacy_valid(static_cast<const u32 *>(stream))) {
        static_cast<LevelDataView *>(data)->file_version = LEVEL_METADATA_INVALID_VERSION;
        return;
    }
    reinterpret_cast<void (*)(void *, void *, u32)>(legacy_read_hook.trampoline)(data, stream, version);
}

/* entry [SP+0x140] is the file version, return a supported version
   in r0 or zero, with flags from comparison against 1 for native validation */
[[gnu::naked]] static void on_file_version() {
    __asm__ volatile(
        "ldr r0, [sp, #0x140]\n"
        "cmp r0, #%c0\n"
        "movhi r0, #0\n"
        "cmp r0, #1\n"
        "ldr pc, =%c1\n"
        :
        : "i"(LEVEL_METADATA_FILE_VERSION_MAX), "i"(SEAM_ExternalFileLevelStorage_read_fileVersionResume));
}

int level_metadata_install_hooks() {
    int result = hook_install_pair(&metadata_read_hook, SEAM_ExternalFileLevelStorage_readLevelDataFromFile,
                                   level_metadata_read, 0xE92D4FF0u, 0xE24DDF57u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&legacy_read_hook, SEAM_LevelData_readLegacy, level_metadata_read_legacy, 0xE92D4070u,
                               0xE24DD008u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&file_version_hook, SEAM_ExternalFileLevelStorage_read_fileVersionHook, on_file_version,
                               0xE59D0140u, 0xE3500001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&commit_hook, SEAM_ExternalFileLevelStorage_saveLevelData, on_commit, 0xE92D4070u,
                               0xE1A05001u);
    if (result) {
        return result;
    }
    return hook_install_pair(&write_hook, SEAM_ExternalFileLevelStorage_writeLevelDat, on_write, 0xE92D43F0u,
                             0xE24DDF4Bu);
}
