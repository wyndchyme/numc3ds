#include "overworld_density.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook heights_hook{};

int overworld_density_install_hooks() {
    return hook_install_pair(&heights_hook, SEAM_RandomLevelSource_getHeights, overworld_get_heights, 0xE92D5FFFu,
                             0xE1A04000u);
}
