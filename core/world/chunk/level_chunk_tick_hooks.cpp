#include "level_chunk_tick_hooks.h"
#include "../../seams.h"
#include "level_chunk_storage.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook random_range_hook{}, random_height_hook{}, pending_section_hook{};

/* entry r4 is LevelChunk, return section array/count in r0/r1
   preserve r2/r3/r12/lr and aligned SP across both lookups */
[[gnu::naked]] static void on_random_section_range() {
    __asm__ volatile(
        "push {r2-r3, r12, lr}\n"
        "mov r0, r4\n"
        "bl level_chunk_subchunk_count\n"
        "push {r0-r1}\n"
        "mov r0, r4\n"
        "bl level_chunk_subchunks\n"
        "pop {r1-r2}\n"
        "pop {r2-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tick_randomRangeResume));
}

/* entry r0 is section count and s0 holds the native unsigned value
   return signed halfword height in r0 and float conversion in s0, SP is unchanged */
[[gnu::naked]] static void on_random_height() {
    __asm__ volatile(
        "lsl r0, r0, #4\n"
        "vcvt.f32.u32 s0, s0\n"
        "sxth r0, r0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tick_randomHeightResume));
}

/* entry r0 is LevelChunk and r1 points to position, return section
   in r2 or branch to missing-section handling, on success load y into r0
   preserve r1/r3/r4/r12/lr and aligned SP across lookup */
[[gnu::naked]] static void on_pending_tick_section() {
    __asm__ volatile(
        "push {r0-r1, r3-r4, r12, lr}\n"
        "ldrsh r1, [r1, #2]\n"
        "asr r1, r1, #4\n"
        "bl level_chunk_subchunk\n"
        "mov r2, r0\n"
        "pop {r0-r1, r3-r4, r12, lr}\n"
        "cmp r2, #0\n"
        "ldreq pc, =%c0\n"
        "ldrsh r0, [r1, #2]\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_PendingTick_execute_sectionMissing), "i"(SEAM_PendingTick_execute_sectionPresent));
}

int level_chunk_tick_install_hooks() {
    int result = hook_install_pair(&random_range_hook, SEAM_LevelChunk_tick_randomRangeHook, on_random_section_range,
                                   0xE594107Cu, 0xE284005Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&random_height_hook, SEAM_LevelChunk_tick_randomHeightHook, on_random_height,
                               0xE1D407BCu, 0xE1A00200u);
    if (result) {
        return result;
    }
    return hook_install_pair(&pending_section_hook, SEAM_PendingTick_execute_sectionHook, on_pending_tick_section,
                             0xE590207Cu, 0xE1D100F2u);
}
