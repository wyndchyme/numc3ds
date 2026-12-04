#ifndef NUMC3DS_GENERATION_TIMING_H
#define NUMC3DS_GENERATION_TIMING_H

#include <3ds/types.h>

/* parts of the overworld prepareHeights pass, in call order */
enum GenerationHeightsPart {
    HEIGHTS_RAW_BIOMES,
    HEIGHTS_DEPTH_NOISE,
    HEIGHTS_SELECTOR_NOISE,
    HEIGHTS_LOWER_NOISE,
    HEIGHTS_UPPER_NOISE,
    HEIGHTS_DENSITY,
    HEIGHTS_INTERPOLATION,
    HEIGHTS_PARTS
};

/* selector blend use in getHeights: samples below 0 read only the lower noise, above 1 only the upper noise, a
   column counts as single when all 17 of its samples fall on the same side */
struct GenerationBlendCounts {
    u32 below, mixed, above, lower_columns, upper_columns, columns;
};

int generation_timing_install();

/* timer start for generation_timing_add_heights; 0 while SD logging is off, any thread */
u32 generation_timing_start();
void generation_timing_add_heights(GenerationHeightsPart part, u32 started);
/* one CLargeCaveFeature::addFeature call made by the cave neighbour port, and one neighbour it skipped */
void generation_timing_add_cave_feature(u32 started);
void generation_timing_add_cave_skip();
void generation_timing_add_blend(const GenerationBlendCounts *counts);

/* raw biome tile cache stats: prepareHeights windows, tiles filled, cells + requests that differed from native
   when verifying, resets for a new layer, voronoi parent requests served from tiles or left to native, and the
   thread cache slot (RAW_BIOME_COUNT_FIELDS or more = none) */
enum { RAW_BIOME_COUNT_FIELDS = 7 };

struct GenerationRawBiomeCounts {
    u32 windows, tile_fills, mismatched_cells, mismatched_requests, layer_resets, voronoi_served, voronoi_native;
    u32 slot;
};

void generation_timing_add_raw_biomes(const GenerationRawBiomeCounts *counts);

#endif
