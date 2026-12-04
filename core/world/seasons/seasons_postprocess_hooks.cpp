#include "seasons_postprocess_hooks.h"
#include "../../seams.h"
#include "../chunk/level_chunk_storage.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook snapshot_range_hook{}, restore_range_hook{}, restore_section_hook{};

/* entry r0 is LevelChunk, return count in r0 and section array
   in r4, preserving r1-r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_snapshot_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "bl level_chunk_subchunk_count\n"
        "mov r4, r0\n"
        "ldr r0, [sp]\n"
        "bl level_chunk_subchunks\n"
        "str r4, [sp]\n"
        "mov r4, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Seasons_postProcess_snapshotRangeResume));
}

/* entry r0 is LevelChunk, return section array/count in r0/r1,
   preserving r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_restore_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #4]\n"
        "ldr r0, [sp]\n"
        "bl level_chunk_subchunks\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Seasons_postProcess_restoreRangeResume));
}

/* entry r0 is LevelChunk, return count in r0 and section array
   in r7, preserving r1-r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_restore_section_range() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "bl level_chunk_subchunks\n"
        "mov r7, r0\n"
        "ldr r0, [sp]\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Seasons_postProcess_restoreSectionResume));
}

int seasons_postprocess_install_hooks() {
    int result = hook_install_pair(&snapshot_range_hook, SEAM_Seasons_postProcess_snapshotRangeHook, on_snapshot_range,
                                   0xE280405Cu, 0xE590007Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&restore_range_hook, SEAM_Seasons_postProcess_restoreRangeHook, on_restore_range,
                               0xE590107Cu, 0xE280005Cu);
    if (result) {
        return result;
    }
    return hook_install_pair(&restore_section_hook, SEAM_Seasons_postProcess_restoreSectionHook,
                             on_restore_section_range, 0xE280705Cu, 0xE590007Cu);
}
