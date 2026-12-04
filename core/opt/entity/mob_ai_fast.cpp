#include "mob_ai_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* MCPE 1.2.13 NearestAttackableTargetGoal::canUse (0x01D93ED4) schedules an unconfigured search every ten
   ticks, staggered by the mob's unique ID, Evidence: re/index/dossiers/bedrock-1.2-mob-target-search.md */

enum {
    GOAL_MOB = 0x34,
    GOAL_RANDOM_INTERVAL = 0x3C,
    LEVEL_CURRENT_TICK = 0xB8, /* Level+0x88 LevelData, +0x30 mCurrentTick */
    TARGET_SEARCH_TICK_INTERVAL = 10
};

constinit static NuMC3DS_Hook can_use_hook{};

/* read the little-endian low and high words separately to support four-byte alignment */
static unsigned long long read_u64(const void *words) {
    const unsigned *word = static_cast<const unsigned *>(words);
    return static_cast<unsigned long long>(word[1]) << 32 | word[0];
}

/* the interval path and the search itself stay in the original function */
static int nearest_attackable_target_goal_can_use(void *goal) {
    int interval = *reinterpret_cast<const int *>(static_cast<const unsigned char *>(goal) + GOAL_RANDOM_INTERVAL);
    if (interval < 1) {
        void *mob = *reinterpret_cast<void **>(static_cast<unsigned char *>(goal) + GOAL_MOB);
        const void *unique_id = reinterpret_cast<const void *(*)(void *)>(SEAM_Entity_getUniqueID)(mob);
        const unsigned char *level = reinterpret_cast<const unsigned char *(*)(void *)>(SEAM_Entity_getLevel)(mob);
        unsigned long long current_tick = read_u64(level + LEVEL_CURRENT_TICK);
        if ((current_tick + read_u64(unique_id)) % TARGET_SEARCH_TICK_INTERVAL != 0) {
            return 0;
        }
    }
    return (reinterpret_cast<int (*)(void *)>(can_use_hook.trampoline))(goal);
}

int mob_ai_fast_install_hooks() {
    return hook_install_pair(&can_use_hook, SEAM_NearestAttackableTargetGoal_canUse,
                             nearest_attackable_target_goal_can_use, 0xE92D4070u, 0xE1A04000u);
}
