#include "level_chunk_blocks.h"
#include "level_chunk_storage.h"
#include "level_chunk_dirty.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook data_hook{}, id_hook{}, brightness_hook{}, raw_brightness_hook{}, skylight_hook{},
    mutation_section_hook{}, mutation_complete_hook{};

[[gnu::used]] static void mutation_complete(void *chunk, const ChunkBlockPos *position, const u8 *old_block,
                                            const u8 *block) asm("mutation_complete");
[[gnu::used]] static void mutation_complete(void *chunk, const ChunkBlockPos *position, const u8 *old_block,
                                            const u8 *block) {
    if (old_block[0] != block[0] || old_block[1] != block[1]) {
        level_chunk_touch_final_section(chunk, level_chunk_subchunk(chunk, static_cast<u32>(position->y) >> 4));
    }
}

[[gnu::naked]] static void on_mutation_complete() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "ldr r0, [sp, #0x38]\n"
        "mov r1, r6\n"
        "mov r2, r5\n"
        "mov r3, r4\n"
        "bl mutation_complete\n"
        "pop {r0-r3, r12, lr}\n"
        "add sp, sp, #0x2c\n"
        "pop {r4-r11, pc}\n");
}

/* entry r8 is section index and [SP+0x20] is LevelChunk, return
   section-slot pointer in r9, preserving r0-r3/r12/lr and SP across lookup
   a missing slot invokes the native break handler */
[[gnu::naked]] static void on_mutation_section() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "ldr r0, [sp, #0x38]\n"
        "mov r1, r8\n"
        "bl level_chunk_subchunk_slot\n"
        "mov r9, r0\n"
        "cmp r9, #0\n"
        "ldreq r0, =%c0\n"
        "blxeq r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Runtime_breakHandlerThunk), "i"(SEAM_LevelChunk_setBlockMutation_sectionResume));
}

int level_chunk_blocks_install_hooks() {
    int result = hook_install_pair(&data_hook, SEAM_LevelChunk_getBlockData, level_chunk_get_block_data, 0xE92D4030u,
                                   0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&id_hook, SEAM_LevelChunk_getBlockIdAtPackedPos, level_chunk_get_block_id, 0xE92D4038u,
                               0xE1D230F2u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&brightness_hook, SEAM_LevelChunk_getBrightness, level_chunk_get_brightness, 0xE92D4030u,
                               0xE1A03001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&raw_brightness_hook, SEAM_LevelChunk_getRawBrightness, level_chunk_get_raw_brightness,
                               0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&skylight_hook, SEAM_LevelChunk_setLight, level_chunk_set_skylight, 0xE92D41F0u, 0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&mutation_section_hook, SEAM_LevelChunk_setBlockMutation_sectionHook,
                               on_mutation_section, 0xE59D0020u, 0xE590107Cu);
    return result ? result
                  : hook_install_pair(&mutation_complete_hook, SEAM_LevelChunk_setBlockMutation_returnHook,
                                      on_mutation_complete, 0xE28DD02Cu, 0xE8BD8FF0u);
}
