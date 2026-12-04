#include "end_terrain.h"
#include "noise/simplex_noise.h"
#include "../../util/math_util.h"

static float clamp_height(float value) {
    return value < -100.0f ? -100.0f : (value > 80.0f ? 80.0f : value);
}

float end_island_height(const void *source, int chunk_x, int chunk_z, int sample_x, int sample_z) {
    float x = static_cast<float>(static_cast<s32>(static_cast<u32>(chunk_x) * 2u + static_cast<u32>(sample_x)));
    float z = static_cast<float>(static_cast<s32>(static_cast<u32>(chunk_z) * 2u + static_cast<u32>(sample_z)));
    float height = clamp_height(fast_sqrt(z * z + x * x) * -8.0f + 100.0f);
    const auto *noise = static_cast<const EndGeneratorNoiseView *>(source)->islands;
    for (int dx = -12; dx <= 12; dx++) {
        s32 candidate_x = static_cast<s32>(static_cast<u32>(chunk_x) + static_cast<u32>(dx));
        s64 wide_x = candidate_x;
        s64 absolute_x = wide_x < 0 ? -wide_x : wide_x;
        float offset_x = static_cast<float>(sample_x - dx * 2);
        for (int dz = -12; dz <= 12; dz++) {
            s32 candidate_z = static_cast<s32>(static_cast<u32>(chunk_z) + static_cast<u32>(dz));
            s64 wide_z = candidate_z;
            if (static_cast<u64>(wide_x * wide_x) + static_cast<u64>(wide_z * wide_z) <= 4096) {
                continue;
            }
            SimplexPosition2 position{static_cast<float>(candidate_x), static_cast<float>(candidate_z)};
            if (simplex_noise_sample_2d(noise, &position) >= -0.9f) {
                continue;
            }
            s64 absolute_z = wide_z < 0 ? -wide_z : wide_z;
            float scale = static_cast<float>((absolute_x * 3439 + absolute_z * 147) % 13 + 9);
            float offset_z = static_cast<float>(sample_z - dz * 2);
            float candidate = clamp_height(100.0f - scale * fast_sqrt(offset_z * offset_z + offset_x * offset_x));
            if (height < candidate) {
                height = candidate;
            }
        }
    }
    return height;
}
