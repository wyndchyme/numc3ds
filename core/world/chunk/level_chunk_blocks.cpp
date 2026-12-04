#include "game_views.h"
#include "level_chunk_blocks.h"
#include "../../seams.h"
#include "level_chunk_storage.h"
#include "../../opt/lighting/subchunk_light_read.h"
using SetLightingByteFn = void (*)(SubChunk *, unsigned int, unsigned char);

static_assert(sizeof(ChunkBlockPos) == 4, "MC3DS 1.9.19 ChunkBlockPos layout");

static unsigned int cell_index(const ChunkBlockPos *position) {
    return (static_cast<unsigned int>(position->x) << 8) + (static_cast<unsigned int>(position->z) << 4) +
           (static_cast<unsigned int>(position->y) & 15u);
}

void level_chunk_get_block_data(unsigned char result[2], const void *chunk, const ChunkBlockPos *position) {
    unsigned int section_index = static_cast<unsigned int>(position->y >> 4);
    const unsigned char *section = reinterpret_cast<const unsigned char *>(level_chunk_subchunk(chunk, section_index));
    if (!section) {
        if (section_index < level_chunk_subchunk_count(chunk)) {
            result[0] = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
            result[1] = 0;
        } else {
            result[0] = *reinterpret_cast<const unsigned char *>(SEAM_FullBlock_outOfRangeId);
            result[1] = *reinterpret_cast<const unsigned char *>(SEAM_FullBlock_outOfRangeData);
        }
        return;
    }
    unsigned int index = cell_index(position);
    unsigned char metadata = section[0x1000 + (index >> 1)];
    result[0] = section[index];
    result[1] = (metadata >> ((index & 1u) * 4u)) & 15u;
}

void level_chunk_get_block_id(unsigned char *result, const void *chunk, const ChunkBlockPos *position) {
    const unsigned char *section = reinterpret_cast<const unsigned char *>(
        level_chunk_subchunk(chunk, static_cast<unsigned int>(position->y >> 4)));
    *result = section ? section[cell_index(position)] : *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
}

void level_chunk_get_brightness(unsigned char result[2], const void *chunk, const ChunkBlockPos *position) {
    const SubChunk *section = level_chunk_subchunk(chunk, static_cast<unsigned int>(position->y >> 4));
    if (!section) {
        result[0] = static_cast<const LevelChunkView *>(chunk)->default_sky_light;
        result[1] = static_cast<const LevelChunkView *>(chunk)->default_block_light;
        return;
    }
    unsigned char light = subchunk_light_read(section, cell_index(position));
    result[0] = light >> 4;
    result[1] = light & 15u;
}

void level_chunk_get_raw_brightness(unsigned char *result, const void *chunk, const ChunkBlockPos *position,
                                    const unsigned char *sky_darken) {
    const SubChunk *section = level_chunk_subchunk(chunk, static_cast<unsigned int>(position->y >> 4));
    if (!section) {
        *result = static_cast<const LevelChunkView *>(chunk)->default_sky_light;
        return;
    }
    unsigned char light = subchunk_light_read(section, cell_index(position));
    unsigned char block = light & 15u;
    unsigned char sky = light >> 4;
    sky = sky > *sky_darken ? sky - *sky_darken : *reinterpret_cast<const unsigned char *>(SEAM_Light_minLight);
    *result = sky > block ? sky : block;
}

void level_chunk_set_skylight(void *chunk, const ChunkBlockPos *position, const unsigned char *brightness) {
    unsigned int section_index = static_cast<unsigned int>(position->y >> 4);
    SubChunk *section = level_chunk_subchunk(chunk, section_index);
    if (!section) {
        if (*brightness == static_cast<LevelChunkView *>(chunk)->default_sky_light) {
            return;
        }
        section = level_chunk_create_subchunk(chunk, section_index, 1);
        if (!section) {
            reinterpret_cast<void (*)()>(SEAM_Runtime_breakHandlerThunk)();
            return;
        }
    }
    unsigned int index = cell_index(position);
    unsigned char light = subchunk_light_read(section, index);
    reinterpret_cast<SetLightingByteFn>(SEAM_SubChunk_setLightingByte)(section, index,
                                                                       (light & 15u) | (*brightness << 4));
}
