#include "../core/seams.h"
#include "achievement_restore.h"

enum {
    ACHIEVEMENT_LEADER_OF_THE_PACK = 0x06,
};

using AchievementVectorPushFn = void (*)(void *achievement_vector, numc3ds_achievement_u32 *achievement_id,
                                         const char *localization_key);
using AchievementManagerGetInstanceFn = void *(*)();
using AchievementManagerUnlockFn = void (*)(void *achievement_manager, numc3ds_achievement_u32 achievement_id,
                                            float progress);

static const char leader_of_the_pack_key[] = "tameWolves";

[[gnu::section(".patch_targets"), gnu::used, gnu::noinline]] void numc3ds_register_iron_golem_and_leader(
    void *achievement_vector, numc3ds_achievement_u32 *achievement_id,
    const char *localization_key) asm("numc3ds_register_iron_golem_and_leader");
[[gnu::section(".patch_targets"), gnu::used, gnu::noinline]] void numc3ds_register_iron_golem_and_leader(
    void *achievement_vector, numc3ds_achievement_u32 *achievement_id, const char *localization_key) {
    AchievementVectorPushFn push =
        reinterpret_cast<AchievementVectorPushFn>(SEAM_AchievementManager_appendAchievement_A);

    push(achievement_vector, achievement_id, localization_key);
    *achievement_id = ACHIEVEMENT_LEADER_OF_THE_PACK;
    push(achievement_vector, achievement_id, leader_of_the_pack_key);
}

[[gnu::section(".patch_targets"), gnu::used, gnu::noinline]] void numc3ds_wolf_on_tame(void *) asm(
    "numc3ds_wolf_on_tame");
[[gnu::section(".patch_targets"), gnu::used, gnu::noinline]] void numc3ds_wolf_on_tame(void *) {
    AchievementManagerGetInstanceFn get_instance =
        reinterpret_cast<AchievementManagerGetInstanceFn>(SEAM_AchievementManager_getInstance);
    AchievementManagerUnlockFn unlock = reinterpret_cast<AchievementManagerUnlockFn>(SEAM_AchievementManager_unlock);

    void *achievement_manager = get_instance();
    if (achievement_manager) {
        unlock(achievement_manager, ACHIEVEMENT_LEADER_OF_THE_PACK, 0.2f);
    }
}
