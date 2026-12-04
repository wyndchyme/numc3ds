#include "chunk_preparation_dependencies.h"
#include "chunk_population_order.h"
#include "chunk_stencil.h"
#include "game_views.h"
#include "../../seams.h"
#include "../../state.h"
#include "level_chunk_storage.h"
#include "../world_views.h"
#include "../../util/math_util.h"
#include <atomic>

struct PreparationFrame {
    void *chunk;
    void *neighbors[8];
};

struct PreparationDependencies {
    void *source;
    PreparationFrame frames[chunk_population_phase_count];
    unsigned depth;
    int requested_position[2];
};

constinit static PreparationDependencies pending{};
enum {
    SOURCE_DIMENSION = 0x0C,
    CAMERA_DIMENSION = 0x374,
    BUILDER_CAMERA = 0x908,
    CAMERA_GRID_COUNT = 0x268,
    CAMERA_GRID_BEGIN = 0x270,
    RENDER_CHUNK_POSITION = 8,
    CHUNK_BLOCKS = 16,
};

static void release_chunk(void *source, void *chunk) {
    if (chunk) {
        void **methods = *static_cast<void ***>(source);
        reinterpret_cast<void (*)(void *, void *)>(methods[4])(source, chunk);
    }
}

static void *request_chunk(void *source, const int position[2], int mode) {
    return (reinterpret_cast<void *(*)(void *, const int *, int)>(SEAM_ChunkSource_getOrLoadChunk))(source, position,
                                                                                                    mode);
}

void chunk_preparation_dependencies_advance() {
    if (!pending.depth) {
        return;
    }
    void *source = pending.source;
    PreparationFrame completed = pending.frames[--pending.depth];
    pending.frames[pending.depth] = {};
    if (!pending.depth) {
        pending.source = nullptr;
    }
    for (void *neighbor : completed.neighbors) {
        release_chunk(source, neighbor);
    }
    release_chunk(source, completed.chunk);
}

int chunk_preparation_dependencies_pending(void **source, void **chunk) {
    if (!pending.depth) {
        return 0;
    }
    *source = pending.source;
    *chunk = pending.frames[pending.depth - 1].chunk;
    return 1;
}

unsigned chunk_preparation_dependencies_generation_positions(const void *source, int positions[8][2]) {
    if (source != pending.source || !pending.depth) {
        return 0;
    }
    unsigned count = 0;
    const auto &frame = pending.frames[pending.depth - 1];
    for (void *value : frame.neighbors) {
        auto *neighbor = static_cast<LevelChunkView *>(value);
        if (neighbor && std::atomic_ref(neighbor->state).load(std::memory_order_acquire) == 0) {
            positions[count][0] = neighbor->position[0];
            positions[count][1] = neighbor->position[1];
            count++;
        }
    }
    return count;
}

void chunk_preparation_dependencies_release() {
    while (pending.depth) {
        chunk_preparation_dependencies_advance();
    }
}

void chunk_preparation_dependencies_release_dimension(const void *dimension) {
    if (pending.source &&
        *reinterpret_cast<void **>(static_cast<u8 *>(pending.source) + SOURCE_DIMENSION) == dimension) {
        chunk_preparation_dependencies_release();
    }
}

static const PlayerView *dimension_loading_player() {
    const auto *player = reinterpret_cast<const PlayerView *(*)(void *)>(SEAM_Player_getPlayer)(s->host.minecraft_game);
    return player && player->loading_stage == LOADING_STAGE_DIMENSION ? player : nullptr;
}

static const void *source_dimension(const void *source) {
    return *reinterpret_cast<void *const *>(static_cast<const u8 *>(source) + SOURCE_DIMENSION);
}

static bool requested_by_loading_region(const PlayerView *player, const void *dimension, const int position[2]) {
    /* PlayerView::dimension is the player's own BlockSource (Player::prepareRegion); compare its dimension */
    const auto *region = static_cast<const BlockSourceView *>(player->dimension);
    if (!region || region->dimension != dimension) {
        return false;
    }
    int x = fast_floor(player->entity.position[0]);
    int z = fast_floor(player->entity.position[2]);
    if (position[0] >= (x - DIMENSION_CHANGE_RADIUS) >> 4 && position[0] <= (x + DIMENSION_CHANGE_RADIUS) >> 4 &&
        position[1] >= (z - DIMENSION_CHANGE_RADIUS) >> 4 && position[1] <= (z + DIMENSION_CHANGE_RADIUS) >> 4) {
        return true;
    }
    int center[2];
    reinterpret_cast<void (*)(int *, const float *)>(SEAM_world_to_chunk_pos)(center, player->entity.position);
    const int *offsets = chunk_stencil_offsets();
    const unsigned count = chunk_stencil_entries();
    for (unsigned index = 0; index < count; index++) {
        if (center[0] + offsets[index * 2] == position[0] && center[1] + offsets[index * 2 + 1] == position[1]) {
            return true;
        }
    }
    return false;
}

void chunk_preparation_dependencies_prune(const void *builder) {
    if (!pending.depth) {
        return;
    }
    const auto *dimension = source_dimension(pending.source);
    if (const auto *player = dimension_loading_player()) {
        // only the spawn stencil gates dimension loading, keep its prerequisites until they can be queued
        if (!requested_by_loading_region(player, dimension, pending.requested_position)) {
            chunk_preparation_dependencies_release();
        }
        return;
    }
    const u8 *camera = *reinterpret_cast<const u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_CAMERA);
    if (dimension != *reinterpret_cast<void *const *>(camera + CAMERA_DIMENSION)) {
        chunk_preparation_dependencies_release();
        return;
    }
    unsigned count = *reinterpret_cast<const unsigned *>(camera + CAMERA_GRID_COUNT);
    void *const *grid = *reinterpret_cast<void *const *const *>(camera + CAMERA_GRID_BEGIN);
    for (unsigned i = 0; i < count; i++) {
        if (!grid[i]) {
            continue;
        }
        const int *position = reinterpret_cast<const int *>(static_cast<const u8 *>(grid[i]) + RENDER_CHUNK_POSITION);
        long long dx =
            static_cast<long long>(position[0]) - static_cast<long long>(pending.requested_position[0]) * CHUNK_BLOCKS;
        long long dz =
            static_cast<long long>(position[2]) - static_cast<long long>(pending.requested_position[1]) * CHUNK_BLOCKS;
        /* a section's native preparation check spans the adjacent columns */
        if (dx >= -CHUNK_BLOCKS && dx <= CHUNK_BLOCKS && dz >= -CHUNK_BLOCKS && dz <= CHUNK_BLOCKS) {
            return;
        }
    }
    chunk_preparation_dependencies_release();
}

static int acquire_neighbors(void *source, unsigned *dependency, int blocked[3]) {
    auto &frame = pending.frames[pending.depth - 1];
    const auto *view = static_cast<const LevelChunkView *>(frame.chunk);
    bool decorating = view->state == 2;
    unsigned dependency_phase = chunk_population_phase_count;
    *dependency = 8;
    int ready = 1;
    unsigned index = 0;
    for (int dz = -1; dz <= 1; dz++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) {
                continue;
            }
            int position[2] = {view->position[0] + dx, view->position[1] + dz};
            auto *neighbor = static_cast<LevelChunkView *>(frame.neighbors[index]);
            if (!neighbor) {
                neighbor = static_cast<LevelChunkView *>(request_chunk(source, position, 1));
                frame.neighbors[index] = neighbor;
            } else if (std::atomic_ref(neighbor->state).load(std::memory_order_acquire) == 0) {
                release_chunk(source, request_chunk(source, position, 1));
            }
            int state = neighbor ? std::atomic_ref(neighbor->state).load(std::memory_order_acquire) : -1;
            int required =
                decorating ? chunk_population_order_required_state(view->position[0], view->position[1], dx, dz) : 2;
            if (state < required) {
                if (ready) {
                    blocked[0] = position[0];
                    blocked[1] = position[1];
                    blocked[2] = state;
                }
                ready = 0;
                unsigned phase = chunk_population_order_phase(position[0], position[1]);
                u32 *queued = state == 2 ? level_chunk_decoration_pending(neighbor, 0) : nullptr;
                if (required == 4 && state == 2 && (!queued || !*queued) && phase < dependency_phase) {
                    *dependency = index;
                    dependency_phase = phase;
                }
            }
            index++;
        }
    }
    return ready;
}

int chunk_preparation_dependencies_acquire(void *source, void **chunk, int blocked[3]) {
    const auto *view = static_cast<const LevelChunkView *>(*chunk);
    if (!pending.depth) {
        if (const auto *player = dimension_loading_player();
            player && !requested_by_loading_region(player, source_dimension(source), view->position)) {
            return 0;
        }
        void *root = request_chunk(source, view->position, 0);
        if (!root) {
            return 0;
        }
        pending.source = source;
        pending.frames[0].chunk = root;
        pending.depth = 1;
        pending.requested_position[0] = view->position[0];
        pending.requested_position[1] = view->position[1];
    }
    if (pending.source != source || pending.frames[pending.depth - 1].chunk != *chunk) {
        return 0;
    }
    for (unsigned phase = 0; phase < chunk_population_phase_count; phase++) {
        unsigned dependency = 8;
        int ready = acquire_neighbors(source, &dependency, blocked);
        if (dependency == 8) {
            return ready;
        }
        if (pending.depth == chunk_population_phase_count) {
            return 0;
        }
        auto *next_view = static_cast<const LevelChunkView *>(pending.frames[pending.depth - 1].neighbors[dependency]);
        void *next = request_chunk(source, next_view->position, 0);
        if (!next) {
            return 0;
        }
        /* the parent keeps its ring while this earlier-phase prerequisite runs */
        pending.frames[pending.depth++].chunk = next;
        *chunk = next;
    }
    return 0;
}
