#ifndef NUMC3DS_CHUNK_GRID_H
#define NUMC3DS_CHUNK_GRID_H

#include "../../game_views.h"
#include "../../seams.h"
#include "../world_views.h"

/* PlayerChunkSource, the chunks around a player in one array */
struct ChunkGridView {
    void **vtable;
    u8 reserved04[0x48];
    int min[3];
    int max[3];
    int size[3];
    int layer; /* cells of one y */
    u8 reserved74[0x8];
    void **begin;
    void **end;
};

static_assert(offsetof(ChunkGridView, min) == 0x4C, "ChunkGridView.min");
static_assert(offsetof(ChunkGridView, size) == 0x64, "ChunkGridView.size");
static_assert(offsetof(ChunkGridView, begin) == 0x7C, "ChunkGridView.begin");

enum {
    CHUNK_SOURCE_GET_EXISTING = 2,
    CHUNK_STATE_LOADED = 6,
};

/* the grid behind a block source, or null when its chunks come from somewhere else */
[[gnu::always_inline]] inline const ChunkGridView *chunk_grid_of(const void *source) {
    const auto *grid = static_cast<const ChunkGridView *>(static_cast<const BlockSourceView *>(source)->chunk_source);
    return grid && reinterpret_cast<u32>(grid->vtable[CHUNK_SOURCE_GET_EXISTING]) ==
                       SEAM_PlayerChunkSource_getExistingChunk
               ? grid
               : nullptr;
}

/* the chunk in the grid at a position, or null */
[[gnu::always_inline]] inline void *chunk_grid_find(const ChunkGridView *grid, int chunk_x, int chunk_z) {
    if (grid->begin == grid->end || grid->min[1] > 0 || grid->max[1] < 0) {
        return nullptr;
    }
    const int x = chunk_x - grid->min[0];
    const int z = chunk_z - grid->min[2];
    if (x < 0 || z < 0 || chunk_x > grid->max[0] || chunk_z > grid->max[2] || x >= grid->size[0] ||
        z >= grid->size[2] || grid->layer <= 0) {
        return nullptr;
    }
    return grid->begin[-grid->min[1] * grid->layer + z * grid->size[0] + x];
}

/* whether every chunk of the range is there and finished */
inline bool chunk_grid_all_loaded(const ChunkGridView *grid, int min_x, int min_z, int max_x, int max_z) {
    for (int z = min_z; z <= max_z; z++) {
        for (int x = min_x; x <= max_x; x++) {
            const auto *chunk = static_cast<const LevelChunkView *>(chunk_grid_find(grid, x, z));
            if (!chunk || chunk->state < CHUNK_STATE_LOADED) {
                return false;
            }
        }
    }
    return true;
}

#endif
