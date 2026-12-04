#include "fishing_hook_collision_fix.h"
#include "../state.h"

constinit static NuMC3DS_Hook state_fishing_hook_hit_check{};

enum { FISHING_HOOK_HIT_RESULT_SIZE = 0x45 };

using FishingHookHitCheckFn = void (*)(void *, void *);
using SynchedEntityDataGetDoubleFn = unsigned long long (*)(void *, int);
using EntityGetLevelFn = void *(*)(void *);
using LevelFetchEntityFn = void *(*)(void *, unsigned long long, int);

static int fishing_hook_has_attached_target(void *hook) {
    unsigned long long id = reinterpret_cast<SynchedEntityDataGetDoubleFn>(SEAM_SynchedEntityData_getDouble)(
        static_cast<u8 *>(hook) + SEAM_Entity_synchedDataOffset, 6);
    if (id == 0xffffffffffffffffULL) {
        return 0;
    }
    void *level = reinterpret_cast<EntityGetLevelFn>(SEAM_Entity_getLevel)(hook);
    return level && reinterpret_cast<LevelFetchEntityFn>(SEAM_Level_fetchEntity)(level, id, 0) != nullptr;
}

static void on_fishing_hook_hit_check(void *result, void *hook) {
    if (!result || !hook) {
        reinterpret_cast<FishingHookHitCheckFn>(state_fishing_hook_hit_check.trampoline)(result, hook);
        return;
    }
    if (fishing_hook_has_attached_target(hook)) {
        zero(result, FISHING_HOOK_HIT_RESULT_SIZE);
        return;
    }
    reinterpret_cast<FishingHookHitCheckFn>(state_fishing_hook_hit_check.trampoline)(result, hook);
}

int fishing_hook_collision_fix_install_hook() {
    NuMC3DS_Hook *hook = &state_fishing_hook_hit_check;

    hook->target = SEAM_FishingHook_hitCheck;
    hook->replacement = reinterpret_cast<u32>(on_fishing_hook_hit_check);
    hook->expected[0] = 0xE92D4FF0u;
    hook->expected[1] = 0xE1A04000u;
    return s->host.install_hook(hook) ? -42 : 0;
}
