#include "world/world_views.h"
#include "game_views.h"
#include "level_chunk_height.h"
#include "../../seams.h"
#include "level_chunk_storage.h"

using SetLightingByteFn = void (*)(SubChunk *, unsigned int, unsigned char);

[[gnu::always_inline]] static inline void set_light(SubChunk *section, unsigned int cell, unsigned char value) {
    unsigned char *light = reinterpret_cast<SubChunkView *>(section)->light;
    if (light) {
        light[cell] = value;
    } else if (value) {
        reinterpret_cast<SetLightingByteFn>(SEAM_SubChunk_setLightingByte)(section, cell, value);
    }
}

void level_chunk_recompute_heightmap(void *chunk, int update_lighting) {
    unsigned char minimum = *reinterpret_cast<const unsigned char *>(SEAM_Light_minLight);
    unsigned char sky = static_cast<LevelChunkView *>(chunk)->default_sky_light > minimum
                            ? *reinterpret_cast<const unsigned char *>(SEAM_Light_maxLight)
                            : minimum;
    unsigned char sky_light = (sky << 4) | (minimum & 15u);
    unsigned char dark = (minimum << 4) | (minimum & 15u);
    const unsigned char *opacity = reinterpret_cast<const unsigned char *>(SEAM_Block_mLightBlock);
    unsigned int count = level_chunk_subchunk_count(chunk);
    SubChunk *const *sections = level_chunk_subchunks(chunk);
    short maximum = static_cast<LevelChunkView *>(chunk)->height;
    short *heightmap = static_cast<LevelChunkView *>(chunk)->heightmap;
    short *rain_heightmap = static_cast<LevelChunkView *>(chunk)->rain_heightmap;
    for (unsigned int x = 0; x < 16; x++) {
        for (unsigned int z = 0; z < 16; z++) {
            int y = static_cast<int>(count * 16) - 1;
            unsigned int column_start = (x << 8) + (z << 4);
            for (; y >= 0; y--) {
                SubChunk *section = sections[static_cast<unsigned int>(y) >> 4];
                unsigned int cell = column_start + (static_cast<unsigned int>(y) & 15u);
                if (opacity[reinterpret_cast<const unsigned char *>(section)[cell]]) {
                    break;
                }
                if (update_lighting) {
                    set_light(section, cell, sky_light);
                }
            }
            unsigned int column = x + z * 16;
            heightmap[column] = y + 1 > maximum ? maximum : static_cast<short>(y + 1);
            rain_heightmap[column] = static_cast<short>(0xFC19);
            if (update_lighting) {
                for (; y >= 0; y--) {
                    unsigned int cell = column_start + (static_cast<unsigned int>(y) & 15u);
                    set_light(sections[static_cast<unsigned int>(y) >> 4], cell, dark);
                }
            }
        }
    }
}
