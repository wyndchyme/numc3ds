#include "subchunk_relighter.h"
#include "initial_lighting_scan.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook construction_sections_hook{}, create_section_hook{}, initial_count_hook{};

/* entry r5 is LevelChunk and r10 is unsigned section index, return
   borrowed section in r0 for indices below 16, preserving r1-r3/r12/lr and SP
   around lookup, later indices continue the native section loop */
[[gnu::naked]] static void on_borrow_section() {
    __asm__ volatile(
        "cmp r10, #16\n"
        "bcs 1f\n"
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "mov r1, r10\n"
        "bl level_chunk_subchunk\n"
        "str r0, [sp]\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        "1: ldr pc, =%c1\n"
        :
        : "i"(SEAM_SubChunkRelighter_ctor_sectionMissing), "i"(SEAM_SubChunkRelighter_ctor_sectionLoop));
}

/* entry r6 is LevelChunk, return section count in r5 and r4 = 0,
   preserving r0-r3/r12/lr and aligned SP around lookup */
[[gnu::naked]] static void on_initial_section_count() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r6\n"
        "bl level_chunk_subchunk_count\n"
        "mov r5, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "mov r4, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_relight_initialCountResume));
}

int subchunk_relighter_install_hooks() {
    int result = hook_install_pair(&construction_sections_hook, SEAM_SubChunkRelighter_ctor_sectionHook,
                                   on_borrow_section, 0xE35A0008u, 0x3A000008u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&create_section_hook, SEAM_SubChunkRelighter_createSubChunk,
                               subchunk_relighter_create_section, 0xE92D4FF0u, 0xE1A06000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&initial_count_hook, SEAM_LevelChunk_relight_initialCountHook, on_initial_section_count,
                               0xE596507Cu, 0xE3A04000u);
    if (result) {
        return result;
    }
    return initial_lighting_scan_install();
}
