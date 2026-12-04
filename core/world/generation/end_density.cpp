#include "end_terrain.h"
#include "noise/improved_noise.h"
#include "../../seams.h"
#include <bit>

using Region3DFn = void (*)(const void *, float *, const NoisePosition *, int, int, int, const NoisePosition *);

void end_get_heights(void *source, float *output, int x, int y, int z) {
    float selector[END_DENSITY_SAMPLES], lower[END_DENSITY_SAMPLES], upper[END_DENSITY_SAMPLES];
    NoisePosition position{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
    NoisePosition scale{std::bit_cast<float>(0x4188E1E5u), std::bit_cast<float>(0x4088E1E5u),
                        std::bit_cast<float>(0x4188E1E5u)};
    auto region = reinterpret_cast<Region3DFn>(SEAM_PerlinNoise_getRegion3D);
    const auto *noise = static_cast<const EndGeneratorNoiseView *>(source);
    region(noise->selector, selector, &position, 3, END_DENSITY_HEIGHT, 3, &scale);
    scale = {std::bit_cast<float>(0x44AB1A5Eu), std::bit_cast<float>(0x442B1A5Eu), std::bit_cast<float>(0x44AB1A5Eu)};
    region(noise->lower, lower, &position, 3, END_DENSITY_HEIGHT, 3, &scale);
    region(noise->upper, upper, &position, 3, END_DENSITY_HEIGHT, 3, &scale);
    for (int sx = 0; sx < 3; sx++) {
        for (int sz = 0; sz < 3; sz++) {
            float island = end_island_height(source, x / 2, z / 2, sx, sz) - 8.0f;
            int first = (sx * 3 + sz) * END_DENSITY_HEIGHT;
            for (int sy = 0; sy < END_DENSITY_HEIGHT; sy++) {
                int index = first + sy;
                float blend = selector[index] * 0.05f + 0.5f;
                float density = lower[index] * 0x1p-9f;
                if (blend >= 0.0f) {
                    density = blend > 1.0f ? upper[index] * 0x1p-9f
                                           : ((upper[index] - lower[index]) * 0x1p-9f) * blend + density;
                }
                density = island + density;
                if (sy >= 15) {
                    float falloff = static_cast<float>(sy - 14) * 0x1p-6f;
                    falloff = falloff > 1.0f ? 1.0f : falloff;
                    density = density * (1.0f - falloff) + falloff * -3000.0f;
                } else if (sy < 8) {
                    float distance = static_cast<float>(8 - sy);
                    density = density * (distance * std::bit_cast<float>(0xBE124925u) + 1.0f) +
                              distance * std::bit_cast<float>(0xC0892493u);
                }
                output[index] = density;
            }
        }
    }
}
