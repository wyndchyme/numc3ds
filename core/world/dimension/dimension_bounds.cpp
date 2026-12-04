#include "dimension_bounds.h"
#include "../world_rules.h"
#include "../../game_views.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook overworld_height_hook{}, end_height_hook{}, end_sea_level_hook{};
constinit static NuMC3DS_Hook bounds_min_hook{}, bounds_max_hook{};

/* entry r1 is minimum y, return r0 = 255 and flags from comparing
   y against 255 for the native clamp, other registers and SP are unchanged */
[[gnu::naked]] static void on_bounds_min() {
    __asm__ volatile(
        "cmp r1, #%c[maximum]\n"
        "mov r0, #%c[maximum]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Bounds_ctor_minHeightResume), [maximum] "i"(EXTENDED_BUILD_HEIGHT - 1));
}

/* entry r0 is minimum y and r10 points to maximum position, return
   section y in r9, r1 = 255, and clamped maximum y in r0, select the native
   clamped or unclamped continuation with its frame intact */
[[gnu::naked]] static void on_bounds_max() {
    __asm__ volatile(
        "mov r1, #%c[maximum]\n"
        "asr r9, r0, #4\n"
        "ldr r0, [r10, #4]\n"
        "cmp r0, #%c[maximum]\n"
        "movgt r0, r1\n"
        "bgt 1f\n"
        "ldr pc, =%c0\n"
        "1: ldr pc, =%c1\n"
        :
        : "i"(SEAM_Bounds_ctor_maxHeightResume), "i"(SEAM_Bounds_ctor_maxHeightClampedResume),
          [maximum] "i"(EXTENDED_BUILD_HEIGHT - 1));
}

/* entry r1 is Level, its +0x164 field selects height 128 or 256
   in r3, return dimension ID zero in r2, other registers and SP are unchanged */
[[gnu::naked]] static void on_overworld_height() {
    __asm__ volatile(
        "ldr r3, [r1, #%c[generator]]\n"
        "cmp r3, #%c[legacy_generator]\n"
        "mov r3, #%c[extended]\n"
        "moveq r3, #%c[legacy]\n"
        "mov r2, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Overworld_ctor_heightResume), [extended] "i"(EXTENDED_BUILD_HEIGHT),
          [legacy] "i"(LEGACY_BUILD_HEIGHT), [legacy_generator] "i"(GENERATOR_LEGACY),
          [generator] "i"(offsetof(LevelView, data) + offsetof(LevelDataView, generator)));
}

/* entry uses the native End constructor frame, return height 256
   in r3 and dimension ID 2 in r2, flags and SP are unchanged */
[[gnu::naked]] static void on_end_height() {
    __asm__ volatile(
        "mov r3, #%c[extended]\n"
        "mov r2, #2\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_TheEndDimension_ctor_heightResume), [extended] "i"(EXTENDED_BUILD_HEIGHT));
}

/* entry r7 is Dimension, store sea level 63 at +20 using r0
   other registers, flags, and SP are unchanged */
[[gnu::naked]] static void on_end_sea_level() {
    __asm__ volatile(
        "mov r0, #63\n"
        "strh r0, [r7, #20]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_TheEndDimension_ctor_seaLevelResume));
}

int dimension_bounds_install_hooks() {
    int result =
        hook_install_pair(&bounds_min_hook, SEAM_Bounds_ctor_minHeightHook, on_bounds_min, 0xE351007Fu, 0xE3A0007Fu);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&bounds_max_hook, SEAM_Bounds_ctor_maxHeightHook, on_bounds_max, 0xE3A0107Fu, 0xE1A09240u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&overworld_height_hook, SEAM_Overworld_ctor_heightHook, on_overworld_height, 0xE3A03080u,
                               0xE3A02000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&end_height_hook, SEAM_TheEndDimension_ctor_heightHook, on_end_height, 0xE3A03080u,
                               0xE3A02002u);
    if (result) {
        return result;
    }
    return hook_install_pair(&end_sea_level_hook, SEAM_TheEndDimension_ctor_seaLevelHook, on_end_sea_level, 0xE3A00020u,
                             0xE1C701B4u);
}
