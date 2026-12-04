#include "world/world_views.h"
#include "block_source_blocks.h"
#include "../seams.h"
#include "chunk/level_chunk_blocks.h"
#include "chunk/level_chunk_storage.h"

using GetChunkFn = void *(*)(const void *, const int chunk_position[2]);

static void *resolve_position(const void *source, const int position[3], ChunkBlockPos *local) {
    if (position[1] < 0 || position[1] >= static_cast<const BlockSourceView *>(source)->height) {
        return nullptr;
    }
    const int chunk_position[2] = {position[0] >> 4, position[2] >> 4};
    void *chunk = reinterpret_cast<GetChunkFn>(SEAM_GetLevelChunk)(source, chunk_position);
    if (chunk) {
        *local = {static_cast<unsigned char>(position[0] & 15), static_cast<unsigned char>(position[2] & 15),
                  static_cast<short>(position[1])};
    }
    return chunk;
}

void block_source_get_block_id(unsigned char *result, const void *source, const int position[3]) {
    ChunkBlockPos local;
    void *chunk = resolve_position(source, position, &local);
    if (!chunk) {
        *result = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
        return;
    }
    level_chunk_get_block_id(result, chunk, &local);
}

void block_source_get_block_data(unsigned char result[2], const void *source, const int position[3]) {
    ChunkBlockPos local;
    void *chunk = resolve_position(source, position, &local);
    if (!chunk) {
        result[0] = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
        result[1] = 0;
        return;
    }
    level_chunk_get_block_data(result, chunk, &local);
}

unsigned char block_source_get_metadata(const void *source, const int position[3]) {
    ChunkBlockPos local;
    void *chunk = resolve_position(source, position, &local);
    if (!chunk || !level_chunk_subchunk(chunk, static_cast<unsigned int>(local.y >> 4))) {
        return 0;
    }
    unsigned char block[2];
    level_chunk_get_block_data(block, chunk, &local);
    return block[1];
}


int block_source_find_spawn_ground(const void *source, int position[3]) {
    const int chunk_position[2] = {position[0] >> 4, position[2] >> 4};
    const void *chunk = reinterpret_cast<GetChunkFn>(SEAM_GetLevelChunk)(source, chunk_position);
    if (!chunk) {
        return 0;
    }

    const int height = static_cast<const BlockSourceView *>(source)->height;
    const int allocated_height = static_cast<int>(level_chunk_subchunk_count(chunk) * SUBCHUNK_HEIGHT);
    int &y = position[1];
    if (y > allocated_height) {
        y = allocated_height;
    }
    const unsigned column = static_cast<unsigned>((position[0] & 15) * 256 + (position[2] & 15) * 16);
    const unsigned char air = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
    int section_index = -1;
    const unsigned char *cells = nullptr;
    auto block_at = [&](int block_y) {
        if (block_y < 0 || block_y >= height) {
            return air;
        }
        const int index = block_y >> 4;
        if (index != section_index) {
            section_index = index;
            const auto *section = level_chunk_subchunk(chunk, static_cast<unsigned>(index));
            cells = section ? reinterpret_cast<const unsigned char *>(section) + column : nullptr;
        }
        return cells ? cells[block_y & 15] : air;
    };

    // the native search finds air first, then tests for solid material starting one block lower
    unsigned char block;
    do {
        block = block_at(y--);
    } while (block != 0 && y >= 0);
    if (block != 0) {
        return 0;
    }

    auto *const *blocks = reinterpret_cast<const unsigned char *const *>(SEAM_BlockRegistry_byNumericId);
    do {
        const void *material = *reinterpret_cast<const void *const *>(blocks[block_at(y)] + 0x30);
        if (reinterpret_cast<int (*)(const void *)>(SEAM_Material_isSolidForPlacement)(material)) {
            return 1;
        }
    } while (--y >= 0);
    return 0;
}
