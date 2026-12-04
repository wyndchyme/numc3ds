#include "level_chunk_height.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook recompute_hook{}, recalc_count_hook{}, rain_count_hook{}, top_solid_count_hook{};

/* entry r7 is LevelChunk, return section count in r1 and signed
   position component in r12 from SP+2, preserve r0/r2-r4/lr and aligned SP */
[[gnu::naked]] static void on_top_solid_section_count() {
    __asm__ volatile(
        "push {r0, r2-r4, r12, lr}\n"
        "mov r0, r7\n"
        "bl level_chunk_subchunk_count\n"
        "mov r1, r0\n"
        "pop {r0, r2-r4, r12, lr}\n"
        "ldrsh r12, [sp, #2]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_getTopSolidBlock_sectionCountResume));
}

/* entry r5 is LevelChunk and r4 points to local position, return
   section count in r0 and reload r1 from position+1, preserve r2-r4/r12/lr and SP */
[[gnu::naked]] static void on_rain_section_count() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "mov r0, r5\n"
        "bl level_chunk_subchunk_count\n"
        "pop {r1-r4, r12, lr}\n"
        "ldrb r1, [r4, #1]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_getTopRainBlockPos_sectionCountResume));
}

/* entry r6 is LevelChunk, return section count in r2 and r10 = SP
   preserve r0/r1/r3/r12/lr and aligned SP around lookup */
[[gnu::naked]] static void on_recalc_section_count() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r6\n"
        "bl level_chunk_subchunk_count\n"
        "str r0, [sp, #8]\n"
        "pop {r0-r3, r12, lr}\n"
        "mov r10, sp\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_recalcHeight_sectionCountResume));
}

int level_chunk_height_install_hooks() {
    int result = hook_install_pair(&recompute_hook, SEAM_LevelChunk_recomputeHeightMap, level_chunk_recompute_heightmap,
                                   0xE92D4FF0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&recalc_count_hook, SEAM_LevelChunk_recalcHeight_sectionCountHook,
                               on_recalc_section_count, 0xE1D627BCu, 0xE1A0A00Du);
    if (result) {
        return result;
    }
    result = hook_install_pair(&rain_count_hook, SEAM_LevelChunk_getTopRainBlockPos_sectionCountHook,
                               on_rain_section_count, 0xE1D507BCu, 0xE5D41001u);
    if (result) {
        return result;
    }
    return hook_install_pair(&top_solid_count_hook, SEAM_LevelChunk_getTopSolidBlock_sectionCountHook,
                             on_top_solid_section_count, 0xE1D717BCu, 0xE1DDC0F2u);
}
