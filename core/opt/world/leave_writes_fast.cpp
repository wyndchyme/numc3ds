#include "leave_writes_fast.h"
#include <atomic>
#include "../../hook_manager.h"
#include "../../seams.h"

/* Destroying a level hands every loaded chunk to the save worker and waits until each one is packed and written. The
   save is only committed by Level::flushPendingAndGetLevelStorage, which SavingScreen calls once the worker is idle and
   before it leaves. What is written after that never gets into the index, so the next load can not find it. While the
   level is being destroyed the worker therefore only frees the chunks. */
enum { LEVEL_STORAGE_OFFSET = 0x80 };

constinit static std::atomic<int> levels_leaving{};
constinit static NuMC3DS_Hook destructor_hook{};

static void *destroy_level(void *level) {
    auto original = reinterpret_cast<void *(*)(void *)>(destructor_hook.trampoline);
    /* a client's level has no storage and must not stop the host's saves */
    if (!*reinterpret_cast<void **>(static_cast<u8 *>(level) + LEVEL_STORAGE_OFFSET)) {
        return original(level);
    }
    levels_leaving.fetch_add(1, std::memory_order_release);
    void *result = original(level);
    levels_leaving.fetch_sub(1, std::memory_order_release);
    return result;
}

static void serialize_record(void *chunk, void *record) {
    if (!levels_leaving.load(std::memory_order_acquire)) {
        reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_serializeStorageRecord)(chunk, record);
    }
}

static int save_record(void *database, void *record) {
    /* a chunk that was skipped above has an empty record, which must never be stored */
    if (levels_leaving.load(std::memory_order_acquire)) {
        return 0;
    }
    return reinterpret_cast<int (*)(void *, void *)>(SEAM_FixedSlotStorageDB_saveRecord)(database, record);
}

int leave_writes_fast_install() {
    /* the save call goes first, so a failed install never leaves an empty record to be stored */
    int result = hook_manager_patch_call(SEAM_SaveDiscardedChunks_saveCall, 0xEBF48D14u, reinterpret_cast<u32>(save_record));
    if (!result) {
        result = hook_manager_patch_call(SEAM_SaveDiscardedChunks_serializeCall, 0xEBFDFB42u,
                                         reinterpret_cast<u32>(serialize_record));
    }
    if (!result) {
        result = hook_install_layer_pair(&destructor_hook, SEAM_Level_destructor, destroy_level, 0xE92D4FF0u, 0xE1A05000u);
    }
    return result;
}
