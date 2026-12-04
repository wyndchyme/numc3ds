#include "world/world_views.h"
#include "overworld_density.h"
#include "noise/improved_noise.h"
#include "../../seams.h"
#include "generation_timing.h"

enum {
    OVERWORLD_BIOME_WEIGHTS = 0x50,
    OVERWORLD_DEPTH_NOISE = 0x30,
    OVERWORLD_SELECTOR_NOISE = 0x24,
    OVERWORLD_LOWER_NOISE = 0x1C,
    OVERWORLD_UPPER_NOISE = 0x20,
};

using Region2DFn = void (*)(const void *, float *, const void *, int, int, const void *, float);
using Region3DFn = void (*)(const void *, float *, const void *, int, int, int, const void *);

static float biome_depth(const void *biome) {
    return (static_cast<const BiomeView *>(biome))->base_height;
}

static float biome_scale(const void *biome) {
    return (static_cast<const BiomeView *>(biome))->height_variation;
}

void overworld_get_heights(void *source, float *output, void *const *biomes, int x, int y, int z) {
    float depth_noise[25], selector[OVERWORLD_DENSITY_SAMPLES];
    float lower[OVERWORLD_DENSITY_SAMPLES], upper[OVERWORLD_DENSITY_SAMPLES];
    float position2[2] = {static_cast<float>(x), static_cast<float>(z)};
    float scale2[2] = {200.0f, 200.0f};
    NoisePosition position = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
    NoisePosition scale = {8.55515f, 4.277575f, 8.55515f};
    const unsigned char *self = static_cast<const unsigned char *>(source);
    const float *weights = reinterpret_cast<const float *>(self + OVERWORLD_BIOME_WEIGHTS);
    u32 started = generation_timing_start();
    reinterpret_cast<Region2DFn>(SEAM_PerlinNoise_getRegion2D)(
        *reinterpret_cast<void *const *>(self + OVERWORLD_DEPTH_NOISE), depth_noise, position2, 5, 5, scale2, 0.5f);
    generation_timing_add_heights(HEIGHTS_DEPTH_NOISE, started);
    started = generation_timing_start();
    reinterpret_cast<Region3DFn>(SEAM_PerlinNoise_getRegion3D)(
        *reinterpret_cast<void *const *>(self + OVERWORLD_SELECTOR_NOISE), selector, &position, 5, 17, 5, &scale);
    generation_timing_add_heights(HEIGHTS_SELECTOR_NOISE, started);
    scale.x = scale.z = 684.412f;
    scale.y = 855.515f;
    started = generation_timing_start();
    reinterpret_cast<Region3DFn>(SEAM_PerlinNoise_getRegion3D)(
        *reinterpret_cast<void *const *>(self + OVERWORLD_LOWER_NOISE), lower, &position, 5, 17, 5, &scale);
    generation_timing_add_heights(HEIGHTS_LOWER_NOISE, started);
    scale.y = 684.412f;
    started = generation_timing_start();
    reinterpret_cast<Region3DFn>(SEAM_PerlinNoise_getRegion3D)(
        *reinterpret_cast<void *const *>(self + OVERWORLD_UPPER_NOISE), upper, &position, 5, 17, 5, &scale);
    generation_timing_add_heights(HEIGHTS_UPPER_NOISE, started);
    started = generation_timing_start();
    GenerationBlendCounts blends = {};

    for (int ix = 0; ix < 5; ix++) {
        for (int iz = 0; iz < 5; iz++) {
            float center = biome_depth(biomes[ix + 22 + iz * 10]);
            float weight_sum = 0.0f;
            float depth_sum = 0.0f;
            float scale_sum = 0.0f;
            for (int dx = 0; dx < 3; dx++) {
                void *first = biomes[ix + 11 + iz * 10 + dx];
                void *middle = biomes[ix + 21 + iz * 10 + dx];
                void *last = biomes[ix + 31 + iz * 10 + dx];
                float first_depth = biome_depth(first);
                float middle_depth = biome_depth(middle);
                float last_depth = biome_depth(last);
                float a = weights[dx] / (first_depth + 2.0f);
                float b = weights[dx + 5] / (middle_depth + 2.0f);
                float c = weights[dx + 10] / (last_depth + 2.0f);
                if (first_depth > center) {
                    a *= 0.5f;
                }
                if (middle_depth > center) {
                    b *= 0.5f;
                }
                if (last_depth > center) {
                    c *= 0.5f;
                }
                weight_sum = c + (b + (a + weight_sum));
                depth_sum = c * last_depth + (b * middle_depth + (a * first_depth + depth_sum));
                scale_sum = c * biome_scale(last) + (b * biome_scale(middle) + (a * biome_scale(first) + scale_sum));
            }

            int column = ix * 5 + iz;
            float depth = depth_sum / weight_sum * 0.5f - 0.125f;
            float biome_height_scale = scale_sum / weight_sum * 0.9f + 0.1f;
            float variation = depth_noise[column] * 0.000125f;
            if (variation < 0.0f) {
                variation = depth_noise[column] * -0.0000375f;
            }
            float shaped = variation * 3.0f - 2.0f;
            if (shaped < 0.0f) {
                shaped = variation * 1.5f - 1.0f;
                if (shaped < -1.0f) {
                    shaped = -1.0f;
                }
                shaped *= 0.35714286565780639648f;
            } else {
                if (shaped > 1.0f) {
                    shaped = 1.0f;
                }
                shaped *= 0.125f;
            }
            float vertical_offset = (depth + shaped * 0.2f) * -4.25f - 8.5f;
            u32 column_below = 0;
            u32 column_above = 0;
            for (int iy = 0; iy < 17; iy++) {
                int index = column * 17 + iy;
                float falloff = (vertical_offset + static_cast<float>(iy)) * 12.0f / biome_height_scale;
                if (falloff < 0.0f) {
                    falloff *= 4.0f;
                }
                float blend = selector[index] * 0.05f + 0.5f;
                column_below += blend < 0.0f;
                column_above += blend > 1.0f;
                float value = lower[index] * 0.00390625f;
                if (!(blend < 0.0f)) {
                    float high = upper[index] * 0.001953125f;
                    if (blend > 1.0f) {
                        value = high;
                    } else {
                        value = blend * (high - value) + value;
                    }
                }
                value -= falloff;
                if (iy > 13) {
                    float distance = static_cast<float>(iy - 13);
                    value = value * (distance * -0.3333333432674407959f + 1.0f) + distance * -3.3333334922790527344f;
                }
                output[index] = value;
            }
            blends.below += column_below;
            blends.above += column_above;
            blends.mixed += 17u - column_below - column_above;
            blends.lower_columns += column_below == 17u;
            blends.upper_columns += column_above == 17u;
            blends.columns++;
        }
    }
    generation_timing_add_heights(HEIGHTS_DENSITY, started);
    generation_timing_add_blend(&blends);
}
