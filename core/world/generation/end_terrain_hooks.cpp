#include "end_terrain.h"
#include "end_population.h"
#include "end_gateway_generation.h"
#include "end_spikes.h"
#include "end_fight_heights.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook island_hook{}, density_hook{}, terrain_hook{};

int end_terrain_install() {
    int result =
        hook_install_pair(&island_hook, SEAM_EndGenerator_islandHeight, end_island_height, 0xE92D4FFFu, 0xED2D8B04u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&density_hook, SEAM_EndGenerator_getHeights, end_get_heights, 0xE92D5FF0u, 0xE1A06001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&terrain_hook, SEAM_EndGenerator_prepareHeights, end_prepare_heights, 0xE92D4FF0u,
                               0xE1A05003u);
    if (!result) {
        result = end_population_install();
    }
    if (!result) {
        result = end_gateway_generation_install();
    }
    if (!result) {
        result = end_spikes_install();
    }
    return result ? result : end_fight_heights_install();
}
