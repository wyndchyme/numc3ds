#include "chunk_population_order.h"
#include "../../game_views.h"
#include "../../seams.h"
#include <atomic>

bool chunk_population_order_ready(void *source, const void *chunk) {
    const auto *view = static_cast<const LevelChunkView *>(chunk);
    auto **methods = *static_cast<void ***>(source);
    auto lookup = reinterpret_cast<LevelChunkView *(*)(void *, const int *)>(methods[2]);
    for (int dz = -1; dz <= 1; dz++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) {
                continue;
            }
            int position[2] = {view->position[0] + dx, view->position[1] + dz};
            auto *neighbor = lookup(source, position);
            int required = chunk_population_order_required_state(view->position[0], view->position[1], dx, dz);
            if (!neighbor || std::atomic_ref(neighbor->state).load(std::memory_order_acquire) < required) {
                return false;
            }
        }
    }
    return true;
}

void chunk_population_order_resume_neighbors(void *source, const void *chunk) {
    const auto *view = static_cast<const LevelChunkView *>(chunk);
    auto **methods = *static_cast<void ***>(source);
    auto lookup = reinterpret_cast<LevelChunkView *(*)(void *, const int *)>(methods[2]);
    for (int dz = -1; dz <= 1; dz++) {
        for (int dx = -1; dx <= 1; dx++) {
            int position[2] = {view->position[0] + dx, view->position[1] + dz};
            auto *neighbor = lookup(source, position);
            if (neighbor && std::atomic_ref(neighbor->state).load(std::memory_order_acquire) == 2) {
                reinterpret_cast<void (*)(void *, void *)>(SEAM_ChunkSource_relightChunk)(source, neighbor);
            }
        }
    }
}
