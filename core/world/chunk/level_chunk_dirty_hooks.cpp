#include "level_chunk_dirty.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook saved_hook{}, unsaved_hook{}, needs_saving_hook{}, tick_max_hook{}, tick_increment_hook{};

/* entry r4 is LevelChunk, preserve r0-r3/r12/lr and aligned SP
   around the dirty-state update, flags follow the helper call ABI */
[[gnu::naked]] static void on_tick_max() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "bl level_chunk_set_unsaved\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tick_dirtyMaxResume));
}

/* entry r4 is LevelChunk, preserve r0-r3/r12/lr and aligned SP
   around dirty-tick advancement, flags follow the helper call ABI */
[[gnu::naked]] static void on_tick_increment() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "bl level_chunk_advance_dirty_ticks\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tick_dirtyIncrementResume));
}

int level_chunk_dirty_install_hooks() {
    int result =
        hook_install_pair(&saved_hook, SEAM_LevelChunk_setSaved, level_chunk_set_saved, 0xE92D4030u, 0xE24DD014u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&unsaved_hook, SEAM_LevelChunk_setUnsaved, level_chunk_set_unsaved, 0xE92D4030u, 0xE24DD014u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&needs_saving_hook, SEAM_LevelChunk_needsSaving, level_chunk_needs_saving, 0xE92D40F0u,
                               0xE24DD00Cu);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&tick_max_hook, SEAM_LevelChunk_tick_dirtyMaxHook, on_tick_max, 0xE58D7004u, 0xE58D7000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&tick_increment_hook, SEAM_LevelChunk_tick_dirtyIncrementHook, on_tick_increment,
                               0xE58D7004u, 0xE58D7000u);
    return result ? result
                  : hook_manager_patch_call(SEAM_LevelChunk_saveAcknowledgementCall, 0xEBF24032u,
                                            reinterpret_cast<u32>(level_chunk_acknowledge_save));
}
