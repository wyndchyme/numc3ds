#include "game_views.h"
#include "achievement_eligibility.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook session_gate_hook{};

/* hosting and joining use the same world eligibility rules as local play */
/* entry uses the native eligibility frame, return r1 = 0 and Z set
   for the common world-eligibility continuation, preserving other registers and SP */
[[gnu::naked]] static void on_session_mode_gate() {
    __asm__ volatile(
        "mov r1, #0\n"
        "cmp r1, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_AchievementManager_sessionGateResume));
}

static int world_disables_achievements(void *level) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_LevelData_achievementsWillBeDisabledOnLoad))(
        reinterpret_cast<unsigned char *>(&static_cast<LevelView *>(level)->data));
}

int achievement_eligibility_install() {
    int result = hook_install_pair(&session_gate_hook, SEAM_AchievementManager_sessionGate, on_session_mode_gate,
                                   0xE5D01254u, 0xE3510000u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_AchievementManager_worldEligibilityCall, 0xEB0BD241u,
                                   reinterpret_cast<unsigned>(world_disables_achievements));
}
