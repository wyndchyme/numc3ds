#include "render_chunk_grid.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook cache_height_hook{}, slot_height_hook{}, column_height_hook{};

/* entry r1 is cache y, return r0 = 255 and r2 = 0 with flags from
   the y comparison for the native clamp, SP is unchanged */
[[gnu::naked]] static void on_cache_height() {
    __asm__ volatile(
        "cmp r1, #255\n"
        "mov r2, #0\n"
        "mov r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_chunkCacheHeightResume));
}

/* entry r1 is slot y, return r0 = 255 and r2 = 0 with flags from
   the y comparison for the native clamp, SP is unchanged */
[[gnu::naked]] static void on_slot_height() {
    __asm__ volatile(
        "cmp r1, #255\n"
        "mov r2, #0\n"
        "mov r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_chunkSlotHeightResume));
}

/* entry r4 is column y, return r0 = 255 with comparison flags for
   the native clamp, SP is unchanged */
[[gnu::naked]] static void on_column_height() {
    __asm__ volatile(
        "cmp r4, #255\n"
        "mov r0, #255\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_columnHeightResume));
}

int render_chunk_grid_install_hooks() {
    int result = hook_install_pair(&cache_height_hook, SEAM_LevelRendererCamera_chunkCacheHeightHook, on_cache_height,
                                   0xE351007Fu, 0xE3A02000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&slot_height_hook, SEAM_LevelRendererCamera_chunkSlotHeightHook, on_slot_height,
                               0xE351007Fu, 0xE3A02000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&column_height_hook, SEAM_LevelRendererCamera_columnHeightHook, on_column_height,
                             0xE354007Fu, 0xE3A0007Fu);
}
