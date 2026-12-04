#include "end_terrain.h"
#include "../../seams.h"
#include <3ds/types.h>
#include <cstddef>

void end_prepare_heights(void *source, void *volume, int chunk_x, int chunk_z) {
    float density[END_DENSITY_SAMPLES];
    end_get_heights(source, density, static_cast<s32>(static_cast<u32>(chunk_x) * 2), 0,
                    static_cast<s32>(static_cast<u32>(chunk_z) * 2));
    auto *target = static_cast<EndTerrainVolume *>(volume);
    u8 end_stone = *(reinterpret_cast<const u8 *const *>(SEAM_BlockRegistry_byNumericId)[121] + 4);
    u8 air = *reinterpret_cast<const u8 *>(SEAM_BlockID_air);
    for (int cx = 0; cx < 2; cx++) {
        for (int cz = 0; cz < 2; cz++) {
            int first = (cx * 3 + cz) * END_DENSITY_HEIGHT;
            int next = first + 3 * END_DENSITY_HEIGHT;
            for (int cy = 0; cy < 32; cy++) {
                float a = density[first + cy];
                float b = density[first + END_DENSITY_HEIGHT + cy];
                float c = density[next + cy];
                float d = density[next + END_DENSITY_HEIGHT + cy];
                float da = density[first + cy + 1] - a;
                float db = density[first + END_DENSITY_HEIGHT + cy + 1] - b;
                float dc = density[next + cy + 1] - c;
                float dd = density[next + END_DENSITY_HEIGHT + cy + 1] - d;
                for (int dy = 0; dy < 4; dy++) {
                    float low = a;
                    float high = b;
                    for (int dx = 0; dx < 8; dx++) {
                        float step = (high - low) * 0.125f;
                        float value = low;
                        u32 x = static_cast<u32>(cx * 8 + dx);
                        u32 y = static_cast<u32>(cy * 4 + dy);
                        for (int dz = 0; dz < 8; dz++) {
                            u32 z = static_cast<u32>(cz * 8 + dz);
                            target->begin[(x * 16 + z) * target->height + y] = value > 0.0f ? end_stone : air;
                            value += step;
                        }
                        high += (d - b) * 0.125f;
                        low += (c - a) * 0.125f;
                    }
                    d += dd * 0.25f;
                    c += dc * 0.25f;
                    b += db * 0.25f;
                    a += da * 0.25f;
                }
            }
        }
    }
}
