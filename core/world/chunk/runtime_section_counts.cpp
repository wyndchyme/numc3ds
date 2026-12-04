#include "runtime_section_reads.h"
#include "level_chunk_storage.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook added_start_hook{}, added_end_hook{}, ground_hook{};

/* each continuation replaces the flags before using them, read the full section
   count directly so block-added callbacks avoid a helper call for every cell */
[[gnu::naked]] static void on_added_start_height() {
    __asm__ volatile(
        "ldr r0, [r4, #%c0]\n"
        "cmp r0, #0\n"
        "ldrne r0, [r0, #%c1]\n"
        "lsl r0, r0, #4\n"
        "ldr pc, =%c2\n"
        :
        : "i"(offsetof(LevelChunkView, extended_storage)), "i"(LEVEL_CHUNK_STORAGE_SECTION_COUNT_OFFSET),
          "i"(SEAM_LevelChunk_addedBlocks_startHeightResume));
}

[[gnu::naked]] static void on_added_end_height() {
    __asm__ volatile(
        "ldr r1, [r4, #%c0]\n"
        "cmp r1, #0\n"
        "ldrne r1, [r1, #%c1]\n"
        "lsl r1, r1, #4\n"
        "ldr pc, =%c2\n"
        :
        : "i"(offsetof(LevelChunkView, extended_storage)), "i"(LEVEL_CHUNK_STORAGE_SECTION_COUNT_OFFSET),
          "i"(SEAM_LevelChunk_addedBlocks_endHeightResume));
}

[[gnu::naked]] static void on_ground_section_count() {
    __asm__ volatile(
        "ldr r1, [r1, #%c0]\n"
        "cmp r1, #0\n"
        "ldrne r1, [r1, #%c1]\n"
        "add r0, r4, #4\n"
        "ldr pc, =%c2\n"
        :
        : "i"(offsetof(LevelChunkView, extended_storage)), "i"(LEVEL_CHUNK_STORAGE_SECTION_COUNT_OFFSET),
          "i"(SEAM_BlockSource_findGround_sectionCountResume));
}

int runtime_section_counts_install() {
    int result = hook_install_pair(&added_start_hook, SEAM_LevelChunk_addedBlocks_startHeightHook,
                                   on_added_start_height, 0xE1D407BCu, 0xE1A00200u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&added_end_hook, SEAM_LevelChunk_addedBlocks_endHeightHook, on_added_end_height,
                               0xE1D417BCu, 0xE1A01201u);
    if (result) {
        return result;
    }
    return hook_install_pair(&ground_hook, SEAM_BlockSource_findGround_sectionCountHook, on_ground_section_count,
                             0xE1D117BCu, 0xE2840004u);
}
