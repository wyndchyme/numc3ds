#include "game_views.h"
#include "old3ds_world_limits.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../util/console_model.h"

enum {
    SPAWN_TICK_INTERVAL = 8,
    AI_NEAR_BLOCKS = 16,
    AI_FAR_BLOCKS = 32,
    RANDOM_TICK_CHUNK_RADIUS = 2,
    MOB_TICK_COUNTER = 0x102C,
    MOB_TARGET_GOALS = 0x10A4,
    MOB_GOALS = 0x1098,
    GOAL_TICK_SLOT = 7,
};

struct GoalSelectorEntry {
    void *goal;
    int priority;
    u8 active;
    u8 starting;
    u8 reserved[2];
};
static_assert(sizeof(GoalSelectorEntry) == 0xC);
static_assert(offsetof(GoalSelectorEntry, active) == 8);

struct GoalSelectorView {
    GoalSelectorEntry *begin;
    GoalSelectorEntry *end;
};

constinit static NuMC3DS_Hook spawn_tick_hook{};
constinit static u32 spawn_ticks{};

static const float *local_player_position() {
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(s->host.minecraft_game);
    return player ? static_cast<const EntityView *>(player)->position : nullptr;
}

static int block_chunk(float coordinate) {
    int block = static_cast<int>(coordinate);
    return (coordinate < static_cast<float>(block) ? block - 1 : block) >> 4;
}

static int spawn_tick(void *factory, void *player) {
    if (++spawn_ticks % SPAWN_TICK_INTERVAL) {
        return 0;
    }
    return (reinterpret_cast<int (*)(void *, void *)>(spawn_tick_hook.trampoline))(factory, player);
}

/* Reevaluate goals every tick near the player, every second tick out to 32 blocks and every fourth beyond */
static bool should_select_goals(const u8 *mob) {
    const float *player = local_player_position();
    if (player) {
        const float *position = reinterpret_cast<const EntityView *>(mob)->position;
        float dx = position[0] - player[0];
        float dy = position[1] - player[1];
        float dz = position[2] - player[2];
        float distance_sq = dx * dx + dy * dy + dz * dz;
        u32 divisor = distance_sq <= static_cast<float>(AI_NEAR_BLOCKS * AI_NEAR_BLOCKS) ? 1
                      : distance_sq <= static_cast<float>(AI_FAR_BLOCKS * AI_FAR_BLOCKS) ? 2
                                                                                         : 4;
        /* the address spreads skipped ticks across mobs */
        return (*reinterpret_cast<const u32 *>(mob + MOB_TICK_COUNTER) + (reinterpret_cast<u32>(mob) >> 4)) %
                   divisor == 0;
    }
    return true;
}

static void tick_target_goals(void *selector) {
    if (should_select_goals(static_cast<const u8 *>(selector) - MOB_TARGET_GOALS)) {
        reinterpret_cast<void (*)(void *)>(SEAM_GoalSelector_tick)(selector);
    }
}

static void tick_mob_goals(GoalSelectorView *selector) {
    if (should_select_goals(reinterpret_cast<const u8 *>(selector) - MOB_GOALS)) {
        reinterpret_cast<void (*)(GoalSelectorView *)>(SEAM_GoalSelector_tick)(selector);
        return;
    }
    // active goals supply per-tick movement, including the bat's flight impulses
    for (const GoalSelectorEntry *entry = selector->begin; entry != selector->end; entry++) {
        if (entry->active) {
            void *goal = entry->goal;
            auto **vtable = *static_cast<void ***>(goal);
            reinterpret_cast<void (*)(void *)>(vtable[GOAL_TICK_SLOT])(goal);
        }
    }
}

static void tick_random_blocks(void *chunk, void *player) {
    const int *chunk_position = static_cast<LevelChunkView *>(chunk)->position;
    const float *position = static_cast<const EntityView *>(player)->position;
    int dx = chunk_position[0] - block_chunk(position[0]);
    int dz = chunk_position[1] - block_chunk(position[2]);
    if (dx < -RANDOM_TICK_CHUNK_RADIUS || dx > RANDOM_TICK_CHUNK_RADIUS || dz < -RANDOM_TICK_CHUNK_RADIUS ||
        dz > RANDOM_TICK_CHUNK_RADIUS) {
        return;
    }
    reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_tickWeatherAndRandomBlocks)(chunk, player);
}

int old3ds_world_limits_install() {
    if (!console_is_old3ds()) {
        return 0;
    }
    int result = hook_install_layer_pair(&spawn_tick_hook, SEAM_MobFactory_tick, spawn_tick, 0xE92D4FF0u, 0xE1A04001u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Mob_tickAiAndControls_targetGoalsCall, 0xEBF38D03u,
                                     reinterpret_cast<u32>(tick_target_goals));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Mob_tickAiAndControls_goalsCall, 0xEBF38D00u,
                                     reinterpret_cast<u32>(tick_mob_goals));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_LevelChunk_tick_randomTicksCall, 0xEBFFEB08u,
                                   reinterpret_cast<u32>(tick_random_blocks));
}
