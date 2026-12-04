#include "noise_fast.h"
#include "../../seams.h"
#include "../../hook_manager.h"

s32 noise_fast_install_hooks() {
    return hook_manager_patch_call(SEAM_PerlinNoise_getRegion_improvedNoiseCall, 0xEB00604Eu,
                                   reinterpret_cast<u32>(improved_noise_read_area));
}
