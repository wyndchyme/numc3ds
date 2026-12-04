#include "simplex_noise.h"
#include "../../../seams.h"
#include "../../../hook_manager.h"

constinit static NuMC3DS_Hook sample_2d_hook{};
constinit static NuMC3DS_Hook sample_3d_hook{};

int simplex_noise_install_hooks() {
    int result = hook_install_pair(&sample_2d_hook, SEAM_SimplexNoise_sample2D, simplex_noise_sample_2d, 0xE92D40F0u,
                                   0xE1A06000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&sample_3d_hook, SEAM_SimplexNoise_getValue3D, simplex_noise_sample_3d, 0xE92D47F0u,
                             0xE1A04000u);
}
