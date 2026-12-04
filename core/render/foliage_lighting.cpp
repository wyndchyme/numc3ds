#include "foliage_lighting.h"
#include <cstddef>
#include "../hook_manager.h"
#include "../seams.h"

enum {
    COMBINER_UNITS = 6,
    SOURCE_PRIMARY_COLOR = 0,
    SOURCE_CONSTANT = 14,
    SOURCE_PREVIOUS = 15,
    OPERAND_COLOR = 0,
    OPERAND_ALPHA = 2,
    COMBINE_REPLACE = 0,
    COMBINE_MODULATE = 1,
    SCALE_ONE = 0,
    FOLIAGE_SHADE_UNIT = 2,
    FOLIAGE_PRESET = 8,
    STATE_DESCRIPTION = 0xB8,
    STATE_REFERENCES = 0x264,
};

/* nn::gd::CTR::CombinerUnitDescription, CTR-SDK 11.6.1 */
struct CombinerUnit {
    unsigned rgb_sources[3];
    unsigned alpha_sources[3];
    unsigned rgb_operands[3];
    unsigned alpha_operands[3];
    unsigned rgb_combine, alpha_combine;
    unsigned rgb_scale, alpha_scale;
};

struct CombinerDescription {
    CombinerUnit units[COMBINER_UNITS];
    unsigned buffer_color;
    unsigned enabled_units;
    unsigned buffer_updates[8];
};

static_assert(sizeof(CombinerUnit) == 0x40, "CTR combiner unit layout");
static_assert(offsetof(CombinerDescription, enabled_units) == 0x184, "CTR combiner unit mask");
static_assert(sizeof(CombinerDescription) == 0x1A8, "CTR combiner description layout");

static unsigned create_foliage_combiner(CombinerDescription *description, void *result) {
    /* Seasonal vertices encode palette coordinates in RGB and AO/face shade in alpha
       MCPE renderchunk.fragment multiplies the sampled foliage by that alpha */
    description->units[FOLIAGE_SHADE_UNIT] = (CombinerUnit){
        .rgb_sources = {SOURCE_PREVIOUS, SOURCE_PRIMARY_COLOR, SOURCE_CONSTANT},
        .alpha_sources = {SOURCE_PREVIOUS, SOURCE_CONSTANT, SOURCE_CONSTANT},
        .rgb_operands = {OPERAND_COLOR, OPERAND_ALPHA, OPERAND_COLOR},
        .alpha_operands = {0, 0, 0},
        .rgb_combine = COMBINE_MODULATE,
        .alpha_combine = COMBINE_REPLACE,
        .rgb_scale = SCALE_ONE,
        .alpha_scale = SCALE_ONE,
    };
    description->enabled_units |= 1u << FOLIAGE_SHADE_UNIT;
    return (reinterpret_cast<unsigned (*)(const void *, void *)>(SEAM_CombinerStage_createState))(description, result);
}

int foliage_lighting_install() {
    int result = hook_manager_patch_call(SEAM_FoliageCombiner_createCall, 0xEBFECA89u,
                                         reinterpret_cast<unsigned>(create_foliage_combiner));
    if (result) {
        return result;
    }
    void **presets = *reinterpret_cast<void ***>(SEAM_FoliageCombiner_presets);
    if (!presets || !presets[FOLIAGE_PRESET]) {
        return 0;
    }
    unsigned char *previous = static_cast<unsigned char *>(presets[FOLIAGE_PRESET]);
    CombinerDescription description = *reinterpret_cast<const CombinerDescription *>(previous + STATE_DESCRIPTION);
    void *replacement = nullptr;
    unsigned created = create_foliage_combiner(&description, &replacement);
    if (created & 0x80000000u) {
        return static_cast<int>(created);
    }
    presets[FOLIAGE_PRESET] = replacement;
    /* CreateState retains one application reference in addition to active bindings
       the SDK releases the old state once both reference counts reach zero */
    --*reinterpret_cast<unsigned *>(previous + STATE_REFERENCES);
    reinterpret_cast<void (*)(void *)>(SEAM_CombinerStage_releaseStateIfUnused)(previous);
    return 0;
}
