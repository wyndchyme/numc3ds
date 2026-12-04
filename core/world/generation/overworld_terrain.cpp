#include "world/world_views.h"
#include "overworld_terrain.h"
#include "overworld_density.h"
#include "../../seams.h"
#include "generation_timing.h"
#include "../../opt/levelgen/raw_biome_cache.h"

enum {
    CHUNK_SOURCE_DIMENSION = 0xC,
    BLOCK_VOLUME_HEIGHT = 0x14,
};

void overworld_prepare_heights(void *source, void *volume, int chunk_x, int chunk_z) {
    void *biomes[100];
    float density[OVERWORLD_DENSITY_SAMPLES];
    void *dimension = *reinterpret_cast<void **>(static_cast<unsigned char *>(source) + CHUNK_SOURCE_DIMENSION);
    void *biome_source = reinterpret_cast<void *(*)(void *)>(SEAM_ThreadLocal_Random_getLocal)(
        static_cast<unsigned char *>((static_cast<DimensionView *>(dimension))->biome_source_tls));
    unsigned int origin_x = static_cast<unsigned int>(chunk_x) * 4u;
    unsigned int origin_z = static_cast<unsigned int>(chunk_z) * 4u;
    u32 started = generation_timing_start();
    raw_biome_cache_fill(biome_source, biomes, static_cast<int>(origin_x - 2u), static_cast<int>(origin_z - 2u));
    generation_timing_add_heights(HEIGHTS_RAW_BIOMES, started);
    overworld_get_heights(source, density, biomes, static_cast<int>(origin_x), 0, static_cast<int>(origin_z));

    unsigned char *blocks = *static_cast<unsigned char **>(volume);
    unsigned int height = *reinterpret_cast<unsigned int *>(static_cast<unsigned char *>(volume) + BLOCK_VOLUME_HEIGHT);
    int sea_level = static_cast<DimensionView *>(dimension)->sea_level;
    void *const *registry = reinterpret_cast<void *const *>(SEAM_BlockRegistry_byNumericId);
    unsigned char stone = *(static_cast<const unsigned char *>(registry[1]) + 4);
    unsigned char water = *(static_cast<const unsigned char *>(registry[9]) + 4);
    unsigned char air = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
    started = generation_timing_start();

    for (int cell_x = 0; cell_x < 4; cell_x++) {
        for (int cell_z = 0; cell_z < 4; cell_z++) {
            int first = (cell_x * 5 + cell_z) * 17;
            int next = first + 5 * 17;
            for (int cell_y = 0; cell_y < 16; cell_y++) {
                float a = density[first + cell_y];
                float b = density[first + 17 + cell_y];
                float c = density[next + cell_y];
                float d = density[next + 17 + cell_y];
                float dy_a = (density[first + cell_y + 1] - a) * 0.125f;
                float dy_b = (density[first + 17 + cell_y + 1] - b) * 0.125f;
                float dy_c = (density[next + cell_y + 1] - c) * 0.125f;
                float dy_d = (density[next + 17 + cell_y + 1] - d) * 0.125f;
                for (int step_y = 0; step_y < 8; step_y++) {
                    int y = cell_y * 8 + step_y;
                    float low = a;
                    float high = b;
                    float dx_low = (c - a) * 0.25f;
                    float dx_high = (d - b) * 0.25f;
                    unsigned char empty = y < sea_level ? water : air;
                    for (int step_x = 0; step_x < 4; step_x++) {
                        unsigned int x = static_cast<unsigned int>(cell_x * 4 + step_x);
                        unsigned int z = static_cast<unsigned int>(cell_z * 4);
                        unsigned int index = (x * 16u + z) * height + static_cast<unsigned int>(y);
                        float dz = (high - low) * 0.25f;
                        float value = low;
                        blocks[index] = value > 0.0f ? stone : empty;
                        value += dz;
                        blocks[index + height] = value > 0.0f ? stone : empty;
                        value += dz;
                        blocks[index + height * 2u] = value > 0.0f ? stone : empty;
                        value += dz;
                        blocks[index + height * 3u] = value > 0.0f ? stone : empty;
                        low += dx_low;
                        high += dx_high;
                    }
                    a += dy_a;
                    b += dy_b;
                    c += dy_c;
                    d += dy_d;
                }
            }
        }
    }
    generation_timing_add_heights(HEIGHTS_INTERPOLATION, started);
}
