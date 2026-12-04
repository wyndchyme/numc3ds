#include "game_views.h"
#include "movement_sound.h"
#include "../hook_manager.h"
#include "../rt.h"

enum {
    ENTITY_MOVEMENT_FLAGS = 0x22C,
};

static void update_physics_steps(void *entity, int on_ground) {
    const u8 *actor = static_cast<const u8 *>(entity);
    const LevelView *level = static_cast<const LevelView *>(reinterpret_cast<const EntityView *>(actor)->level);
    /* mob::tick measures client movement after physics and interpolation, server actors and non-mob entities keep
       their native movement path */
    if (level->client_side && (*reinterpret_cast<const u32 *>(actor + ENTITY_MOVEMENT_FLAGS) & 2u)) {
        return;
    }
    reinterpret_cast<void (*)(void *, int)>(SEAM_Entity_updateStepDistanceAndSounds)(entity, on_ground);
}

int movement_sound_install() {
    int result = hook_manager_patch_call(SEAM_Entity_move_stepSoundCall, 0xEBFFE2D1u,
                                         reinterpret_cast<u32>(update_physics_steps));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_RemotePlayer_aiStep_stepSoundCall, 0xEB103368u,
                                     reinterpret_cast<u32>(update_physics_steps));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_ServerPlayer_aiStep_stepSoundCall, 0xEB1016A0u,
                                   reinterpret_cast<u32>(update_physics_steps));
}
