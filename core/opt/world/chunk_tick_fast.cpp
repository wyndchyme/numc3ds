#include "game_views.h"
#include "../../../diagnostics/timing.h"
#include "chunk_tick_fast.h"
#include "block_entity_tick_scratch.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../../diagnostics/frame_timing.h"
#include "loading_preloads.h"
#include "../../world/chunk/chunk_stencil.h"
#include "../../world/chunk/chunk_preparation_progress.h"
#include "../../world/chunk/chunk_preparation_dependencies.h"
#include "../../util/math_util.h"

enum {
    DIMENSION_CHUNK_SOURCE = 0x10,
};

enum {
    CHUNK_SOURCE_VTBL_GET_CHUNK = 2,
    ENTITY_VTBL_CAN_INTERACT = 136,
    PLAYER_VTBL_INTERACT = 37,
};

constinit static NuMC3DS_Hook s_tick_hook{};

using WorldToChunkPosFn = void (*)(int *out_pos, const void *vec3_pos);
using GetChunkFn = int (*)(void *source, const int *pos);
using WasTickedFn = int (*)(void *chunk, const u64 *tick);
using ChunkAltTickFn = void (*)(void *chunk, void *player_field);
using PlayerPostTickFn = void (*)(void *player, void *player_field);

static int player_tick_world_fast(void *player, const u64 *tick) {
    if (!player) {
        return 0;
    }
    if (!static_cast<PlayerView *>(player)->ticking_enabled) {
        return 0;
    }

    int center_pos[2];
    reinterpret_cast<WorldToChunkPosFn>(SEAM_world_to_chunk_pos)(center_pos,
                                                                 static_cast<PlayerView *>(player)->entity.position);

    void *level = static_cast<PlayerView *>(player)->entity.level;
    if (!level) {
        return 0;
    }

    void *dimension = static_cast<PlayerView *>(player)->dimension;
    if (!dimension) {
        return 0;
    }

    void *chunk_source = *reinterpret_cast<void **>(static_cast<u8 *>(dimension) + DIMENSION_CHUNK_SOURCE);
    if (!chunk_source) {
        return 0;
    }

    void **source_vtable = *static_cast<void ***>(chunk_source);
    GetChunkFn get_chunk = reinterpret_cast<GetChunkFn>(source_vtable[CHUNK_SOURCE_VTBL_GET_CHUNK]);

    int flag1 = static_cast<LevelView *>(level)->client_side;
    int flag2 = static_cast<LevelView *>(level)->alternate_chunk_tick;
    int use_alt_tick = (flag1 == 0 && flag2 != 0);

    void *player_field = static_cast<PlayerView *>(player)->entity.region;
    const int *offsets = chunk_stencil_offsets();
    int entries = static_cast<int>(chunk_stencil_entries());

    int cx = center_pos[0];
    int cz = center_pos[1];
    int chunk_tick_count = 0;
    void *preparation_chunk = nullptr;
    int preparation_state = 0;
    u32 started = diagnostic_clock_milliseconds();
    BlockEntityTickScratch scratch;
    block_entity_tick_scratch_begin(&scratch);
    ChunkTickFunction tick_chunk = frame_timing_chunk_tick_function();

    for (int i = 0; i < entries; i++) {
        int pos[2];
        pos[0] = cx + offsets[i * 2];
        pos[1] = cz + offsets[i * 2 + 1];

        void *chunk = reinterpret_cast<void *>(get_chunk(chunk_source, pos));
        if (!chunk) {
            continue;
        }

        int state = static_cast<LevelChunkView *>(chunk)->state;
        if (state < 2) {
            continue;
        }
        chunk_tick_count++;
        if (state < 6) {
            if ((state == 2 || state == 4) && (!preparation_chunk || (state == 2 && preparation_state != 2))) {
                preparation_chunk = chunk;
                preparation_state = state;
            }
            continue;
        }
        chunk_tick_count++;

        if (reinterpret_cast<WasTickedFn>(SEAM_wasTickedThisTick)(chunk, tick)) {
            continue;
        }

        if (use_alt_tick) {
            reinterpret_cast<ChunkAltTickFn>(SEAM_LevelChunk_altTick)(chunk, player_field);
        } else {
            tick_chunk(chunk, player, tick);
        }
    }

    block_entity_tick_scratch_end(&scratch);
    /* a dimension change also waits for BlockSource::hasChunksAt(position, 32), which reaches past the tick stencil
       (3x3 on Old 3DS), once the stencil is prepared, keep feeding the nearest unprepared chunk of that area */
    if (!preparation_chunk && static_cast<PlayerView *>(player)->loading_stage == LOADING_STAGE_DIMENSION) {
        const float *position = static_cast<PlayerView *>(player)->entity.position;
        int x = fast_floor(position[0]);
        int z = fast_floor(position[2]);
        unsigned best = ~0u;
        for (int chunk_z = (z - DIMENSION_CHANGE_RADIUS) >> 4; chunk_z <= (z + DIMENSION_CHANGE_RADIUS) >> 4; chunk_z++) {
            for (int chunk_x = (x - DIMENSION_CHANGE_RADIUS) >> 4; chunk_x <= (x + DIMENSION_CHANGE_RADIUS) >> 4;
                 chunk_x++) {
                int pos[2] = {chunk_x, chunk_z};
                void *chunk = reinterpret_cast<void *>(get_chunk(chunk_source, pos));
                if (!chunk) {
                    continue;
                }
                int state = static_cast<LevelChunkView *>(chunk)->state;
                if (state != 2 && state != 4) {
                    continue;
                }
                unsigned distance = static_cast<unsigned>(chunk_x > cx ? chunk_x - cx : cx - chunk_x) +
                                    static_cast<unsigned>(chunk_z > cz ? chunk_z - cz : cz - chunk_z);
                if (distance < best) {
                    best = distance;
                    preparation_chunk = chunk;
                }
            }
        }
    }
    if (preparation_chunk) {
        chunk_preparation_progress_tick(chunk_source, preparation_chunk);
    }
    u32 chunks_finished = diagnostic_clock_milliseconds();
    reinterpret_cast<PlayerPostTickFn>(SEAM_player_post_tick)(player, player_field);
    frame_timing_player_sections(player, started, chunks_finished, diagnostic_clock_milliseconds());

    int is_client = (flag1 != 0);
    if (!is_client && static_cast<PlayerView *>(player)->loading == 0) {
        using HealthFn = int (*)(void *player);
        using RecheckSpawnFn = void (*)(void *player);
        int stop = 0;
        if (!static_cast<PlayerView *>(player)->spawned) {
            stop = 1;
        } else {
            int health = reinterpret_cast<HealthFn>(SEAM_Mob_getHealth)(player);
            if (health <= 0 || static_cast<PlayerView *>(player)->spawn_mode == 4) {
                stop = 1;
            }
        }
        if (stop) {
            reinterpret_cast<RecheckSpawnFn>(SEAM_Player_recheckSpawnPosition)(player);
        }
    }

    if (static_cast<PlayerView *>(player)->spawned) {
        u32 *uuid_ptr = static_cast<PlayerView *>(player)->interaction_entity_id;
        if (uuid_ptr[0] != 0xFFFFFFFFu || uuid_ptr[1] != 0xFFFFFFFFu) {
            using FindEntityFn = void *(*)(void *level, int zero, u32 u1, u32 u2, int stack_zero);
            void *target =
                reinterpret_cast<FindEntityFn>(SEAM_Level_fetchEntity)(level, 0, uuid_ptr[0], uuid_ptr[1], 0);
            if (target) {
                void **target_vtable = *static_cast<void ***>(target);
                using CanInteractFn = int (*)(void *target, void *player);
                CanInteractFn can_interact = reinterpret_cast<CanInteractFn>(target_vtable[ENTITY_VTBL_CAN_INTERACT]);
                if (can_interact(target, player)) {
                    using DistanceToSqrFn = float (*)(void *target, void *player);
                    float dist_sq =
                        reinterpret_cast<DistanceToSqrFn>(SEAM_Entity_distanceToEntitySquared)(target, player);
                    if (dist_sq < 36.0f) {
                        void **player_vtable = *static_cast<void ***>(player);
                        using InteractFn = void (*)(void *player, void *target);
                        InteractFn interact = reinterpret_cast<InteractFn>(player_vtable[PLAYER_VTBL_INTERACT]);
                        interact(player, target);
                    }
                }
            }
            uuid_ptr[0] = 0xFFFFFFFFu;
            uuid_ptr[1] = 0xFFFFFFFFu;
        }
    }

    return chunk_tick_count;
}

static int timed_player_tick_world(void *player, const u64 *tick) {
    int ready = frame_timing_player_simulation(player, tick, player_tick_world_fast);
    loading_preloads_tick(player, ready);
    return ready;
}

int chunk_tick_fast_install_hooks() {
    s_tick_hook.target = SEAM_Player_tickWorld;
    s_tick_hook.replacement = reinterpret_cast<u32>(timed_player_tick_world);
    s_tick_hook.expected[0] = 0xE92D47F0u;
    s_tick_hook.expected[1] = 0xE1A05000u;
    if (s->host.install_hook(&s_tick_hook)) {
        return -81;
    }
    return 0;
}
