#include "boat_control_fix.h"
#include "../state.h"

constinit static NuMC3DS_Hook state_boat_control{};

using BoatControlFn = void (*)(void *);
using EntityHasCategoryFn = int (*)(void *, u32);
using BoatSetPaddleStateFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, float);

static int boat_has_player_controller(void *boat) {
    if (!boat) {
        return 0;
    }
    void **riders = *reinterpret_cast<void ***>(static_cast<u8 *>(boat) + SEAM_Boat_riderVectorOffset);
    void **rider_end =
        *reinterpret_cast<void ***>(static_cast<u8 *>(boat) + SEAM_Boat_riderVectorOffset + sizeof(void *));
    if (!riders || riders == rider_end || !riders[0]) {
        return 0;
    }
    return (reinterpret_cast<EntityHasCategoryFn>(SEAM_Entity_hasCategory))(riders[0], 1u) != 0;
}

static void boat_clear_paddle_input(void *boat) {
    *reinterpret_cast<float *>(static_cast<u8 *>(boat) + SEAM_Boat_leftPaddleForceOffset) = 0.0f;
    *reinterpret_cast<float *>(static_cast<u8 *>(boat) + SEAM_Boat_rightPaddleForceOffset) = 0.0f;
    reinterpret_cast<BoatSetPaddleStateFn>(SEAM_Boat_setPaddleState)(boat, 0, 0.0f);
    reinterpret_cast<BoatSetPaddleStateFn>(SEAM_Boat_setPaddleState)(boat, 1, 0.0f);
}

static void on_boat_control(void *boat) {
    if (boat && !boat_has_player_controller(boat)) {
        boat_clear_paddle_input(boat);
    }
    reinterpret_cast<BoatControlFn>(state_boat_control.trampoline)(boat);
}

int boat_control_fix_install_hook() {
    NuMC3DS_Hook *hook = &state_boat_control;

    hook->target = SEAM_Boat_control;
    hook->replacement = reinterpret_cast<u32>(on_boat_control);
    hook->expected[0] = 0xE92D47F0u;
    hook->expected[1] = 0xE1A04000u;
    return s->host.install_hook(hook) ? -41 : 0;
}
