#include "ore_angle_parity.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../util/math_util.h"

constinit static NuMC3DS_Hook angle_hook{};

[[gnu::naked]] static void ore_angle_constants() {
    __asm__ volatile(
        "vmul.f32 s1, s1, s3\n"
        "vmov.f32 s3, s1\n"
        "ldr pc, =%c0\n"
        : : "i"(SEAM_OreFeature_angleContinue));
}

static int *ore_block_position(int *position, const float *bounds) {
    position[0] = fast_floor(bounds[0]);
    position[1] = fast_floor(bounds[1]);
    position[2] = fast_floor(bounds[2]);
    return position;
}

int ore_angle_parity_install_hooks() {
    int result = hook_install_pair(&angle_hook, SEAM_OreFeature_angleHook, ore_angle_constants,
                                   0xEE200A20u, 0xEDD70A00u);
    if (!result) {
        result = hook_manager_patch_call(SEAM_OreFeature_minimumBlockPosCall, 0xEBFECB37u,
                                         reinterpret_cast<u32>(ore_block_position));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_OreFeature_maximumBlockPosCall, 0xEBFECB2Fu,
                                         reinterpret_cast<u32>(ore_block_position));
    }
    return result;
}
