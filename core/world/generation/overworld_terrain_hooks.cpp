#include "overworld_terrain.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook prepare_hook{};

int overworld_terrain_install_hooks() {
    return hook_install_pair(&prepare_hook, SEAM_RandomLevelSource_prepareHeights, overworld_prepare_heights,
                             0xE92D5FFFu, 0xE1A04003u);
}
