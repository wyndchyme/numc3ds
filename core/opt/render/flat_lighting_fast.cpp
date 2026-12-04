#include "flat_lighting_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

static float shade_power(float base, float exponent) {
    /* the AO path already bypasses powf for an exponent of one */
    if (exponent == 1.0f) {
        return base;
    }
    return (reinterpret_cast<float (*)(float, float)>(SEAM_BlockTessellator_shadePower))(base, exponent);
}

int flat_lighting_fast_install_calls() {
    static const unsigned calls[3] = {SEAM_BlockTessellator_flatBottomPowerCall,
                                      SEAM_BlockTessellator_flatNorthPowerCall,
                                      SEAM_BlockTessellator_flatWestPowerCall};
    static const unsigned expected[3] = {0xEB112C84u, 0xEB112C7Eu, 0xEB112C78u};
    for (unsigned i = 0; i < 3; i++) {
        int result = hook_manager_patch_call(calls[i], expected[i], reinterpret_cast<unsigned>(shade_power));
        if (result) {
            return result;
        }
    }
    return 0;
}
