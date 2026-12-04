#include "block_tessellator_cache.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook block_height_hook{}, light_height_hook{}, below_height_hook{};

/* entry: r0 is the cache and r1 is block position, return y in r2
   and compare it with source height using r12, SP and r0/r1 are preserved */
[[gnu::naked]] static void on_block_height() {
    __asm__ volatile(
        "ldr r2, [r1, #4]\n"
        "ldr r12, [r0, #12]\n"
        "ldrsh r12, [r12, #0x18]\n"
        "cmp r2, r12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_BlockTessellatorCache_getBlock_heightResume));
}

/* entry: r5 is the cache and r0 is y, set r8 to cache+0x3000 and
   compare y with source height in r12, SP is unchanged */
[[gnu::naked]] static void on_light_height() {
    __asm__ volatile(
        "add r8, r5, #0x3000\n"
        "ldr r12, [r5, #12]\n"
        "ldrsh r12, [r12, #0x18]\n"
        "cmp r0, r12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_BlockTessellatorCache_getLightColor_heightResume));
}

/* entry: r5 is the cache and r0 is y, set r1 to SP+8 and compare y
   with source height in r12, SP is unchanged */
[[gnu::naked]] static void on_below_height() {
    __asm__ volatile(
        "add r1, sp, #8\n"
        "ldr r12, [r5, #12]\n"
        "ldrsh r12, [r12, #0x18]\n"
        "cmp r0, r12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_BlockTessellatorCache_getLightColor_belowHeightResume));
}

int block_tessellator_cache_install_hooks() {
    int result = hook_install_pair(&block_height_hook, SEAM_BlockTessellatorCache_getBlock_heightHook, on_block_height,
                                   0xE5912004u, 0xE3520080u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&light_height_hook, SEAM_BlockTessellatorCache_getLightColor_heightHook, on_light_height,
                               0xE2858A03u, 0xE3500080u);
    if (result) {
        return result;
    }
    return hook_install_pair(&below_height_hook, SEAM_BlockTessellatorCache_getLightColor_belowHeightHook,
                             on_below_height, 0xE28D1008u, 0xE3500080u);
}
