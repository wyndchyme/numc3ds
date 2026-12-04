#include "world/storage/storage_views.h"
#include "game_views.h"
#include "fixed_slot_failure.h"
#include "chunk_storage.h"
#include "../../rt.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/world_save_decisions.h"

constinit static NuMC3DS_Hook load_result_hook{}, generation_hook{}, save_guard_hook{};

static void *source_storage(const void *source) {
    return (static_cast<const ChunkSourceView *>(source))->storage;
}

static int is_corrupt(const void *storage) {
    return (static_cast<const LevelStorageView *>(storage))->corrupt == 1;
}

int fixed_slot_source_is_corrupt(const void *source) asm("fixed_slot_source_is_corrupt");
int fixed_slot_source_is_corrupt(const void *source) {
    return is_corrupt(source_storage(source));
}

int fixed_slot_record_can_save(const void *database) asm("fixed_slot_record_can_save");
int fixed_slot_record_can_save(const void *database) {
    const void *storage = static_cast<const FixedSlotDatabaseView *>(database)->storage;
    int reason;
    if (!storage) {
        reason = SAVE_BLOCK_NO_STORAGE;
    } else {
        if (is_corrupt(storage)) {
            reason = SAVE_BLOCK_CORRUPT;
        } else {
            reason = -1;
        }
    }
    save_decision_record(reason);
    return reason < 0;
}

int fixed_slot_chunk_load_result(void *source, const void *record, int loaded) asm("fixed_slot_chunk_load_result");
int fixed_slot_chunk_load_result(void *source, const void *record, int loaded) {
    void *storage = source_storage(source);
    if (is_corrupt(storage)) {
        return 0;
    }
    if (loaded && record) {
        const u8 *data = static_cast<const u8 *>(record);
        const u32 *raw =
            reinterpret_cast<const u32 *>((reinterpret_cast<const FixedSlotRecordView *>(data))->raw[0].handle);
        const u32 *compressed =
            reinterpret_cast<const u32 *>((reinterpret_cast<const FixedSlotRecordView *>(data))->compressed[0].handle);
        if (raw[-1] || compressed[-1]) {
            return 1;
        }
        const s32 *fields = static_cast<const s32 *>(record);
        save_decision_mark_corrupt("loaded_record_empty", 1, fields[1], fields[2], static_cast<u32>(fields[3]));
    } else if (record) {
        void *database = static_cast<LevelStorageView *>(storage)->database;
        const u32 *fields = static_cast<const u32 *>(record);
        void *lock = static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(database))->mutex);
        reinterpret_cast<void (*)(void *)>(SEAM_FixedSlotStorageDB_mutexLock)(lock);
        int missing = !chunk_storage_record_exists(database, record);
        reinterpret_cast<void (*)(void *)>(SEAM_FixedSlotStorageDB_mutexUnlock)(lock);
        if (missing) {
            return 0;
        }
        save_decision_mark_corrupt("indexed_record_unreadable", 1, static_cast<s32>(fields[1]),
                                   static_cast<s32>(fields[2]), fields[3]);
    } else {
        save_decision_mark_corrupt("load_failed_without_record", 0, 0, 0, 0);
    }
    static_cast<LevelStorageView *>(storage)->corrupt = 1;
    return 0;
}

/* entry r0 is load result, r4 is chunk position, and r5 is source
   return classified result in r0 and compare it with zero, preserve r1-r4/r12/lr
   and aligned SP around classification */
[[gnu::naked]] static void on_load_result() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "mov r2, r0\n"
        "mov r1, r4\n"
        "mov r0, r5\n"
        "bl fixed_slot_chunk_load_result\n"
        "pop {r1-r4, r12, lr}\n"
        "cmp r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunkStorage_loadChunk_resultResume));
}

/* entry r5 is source, with r6/r7 as generation arguments, preserve
   r0-r3/r12/lr around the corruption query, a corrupt source exits with r0 = 0,
   otherwise restore generation arguments in r1/r2, SP is unchanged */
[[gnu::naked]] static void on_generation() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "bl fixed_slot_source_is_corrupt\n"
        "cmp r0, #0\n"
        "pop {r0-r3, r12, lr}\n"
        "movne r0, #0\n"
        "ldrne pc, =%c0\n"
        "mov r2, r7\n"
        "mov r1, r6\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_LevelChunkStorage_loadChunk_exit), "i"(SEAM_LevelChunkStorage_loadChunk_generationResume));
}

/* entry r7 is the save record and r5 is the database, preserve
   r0-r3/r12/lr across the record check, failure takes the unlocked exit, success
   returns r6 = original r1 and r0 = database with the native frame intact */
[[gnu::naked]] static void on_save_guard() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r7\n"
        "bl fixed_slot_record_can_save\n"
        "cmp r0, #0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldreq pc, =%c0\n"
        "mov r6, r1\n"
        "mov r0, r5\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_FixedSlotStorageDB_saveRecord_unlockedExit), "i"(SEAM_FixedSlotStorageDB_saveRecord_guardResume));
}

int fixed_slot_failure_install_hooks() {
    int result = hook_install_pair(&load_result_hook, SEAM_LevelChunkStorage_loadChunk_resultHook, on_load_result,
                                   0xE3500000u, 0xE320F000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&generation_hook, SEAM_LevelChunkStorage_loadChunk_generationHook, on_generation,
                               0xE1A02007u, 0xE1A01006u);
    if (result) {
        return result;
    }
    return hook_install_pair(&save_guard_hook, SEAM_FixedSlotStorageDB_saveRecord_guardHook, on_save_guard, 0xE1A06001u,
                             0xE1A00005u);
}
