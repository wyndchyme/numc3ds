#ifndef NUMC3DS_BLOCK_SOURCE_CHUNK_LOOKUP_H
#define NUMC3DS_BLOCK_SOURCE_CHUNK_LOOKUP_H

#include "world_views.h"
#include "../game_views.h"
#include "../seams.h"

/* the returned chunk is borrowed under the native getChunk lifetime contract */
[[gnu::always_inline]] inline void *block_source_find_chunk(const void *source, const int position[3]) {
    auto *chunk = static_cast<LevelChunkView *>(static_cast<const BlockSourceView *>(source)->cached_chunk);
    if (chunk && chunk->position[0] == position[0] >> 4 && chunk->position[1] == position[2] >> 4) {
        return chunk;
    }
    int coordinate[2] = {position[0] >> 4, position[2] >> 4};
    return reinterpret_cast<void *(*)(const void *, const int *)>(SEAM_GetLevelChunk)(source, coordinate);
}

#endif
