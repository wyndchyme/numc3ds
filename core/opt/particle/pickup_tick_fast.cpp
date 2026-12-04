#include "opt/particle/particle_view.h"

#include "pickup_tick_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

enum {
    PICKUP_VTBL_TICK = 2,
    PICKUP_VTBL_EXPIRED = 4,
};

using PickupTickFn = void (*)(void *);
using PickupExpiredFn = int (*)(void *);
using PickupDeleteFn = void (*)(void *);

constinit static NuMC3DS_Hook pickup_loop_hook{}, particle_tick_hook{};

[[gnu::used, gnu::noinline]] static void pickup_tick_fast(void *engine) asm("pickup_tick_fast");
[[gnu::used, gnu::noinline]] static void pickup_tick_fast(void *engine) {
    PickupAnimations *animations = &static_cast<ParticleEngineView *>(engine)->pickup_animations;
    unsigned int index = 0;
    while (index < static_cast<unsigned int>(animations->end - animations->begin)) {
        void **slot = animations->begin + index;
        reinterpret_cast<PickupTickFn>((*static_cast<void ***>(*slot))[PICKUP_VTBL_TICK])(*slot);
        if (!reinterpret_cast<PickupExpiredFn>((*static_cast<void ***>(*slot))[PICKUP_VTBL_EXPIRED])(*slot)) {
            ++index;
            continue;
        }

        /* keep survivor order and the native ownership visible to destructors */
        slot = animations->begin + index;
        void **end = animations->end;
        void *expired = *slot;
        for (void **next = slot + 1; next < end; next++) {
            next[-1] = *next;
        }
        end[-1] = expired;
        if (expired) {
            reinterpret_cast<PickupDeleteFn>((*static_cast<void ***>(expired))[1])(expired);
        }
        end[-1] = nullptr;
        --animations->end;
    }
}

/* entry at 0x0025224C: Z = native particle tick eligibility, r5 = ClientInstance (+0x644 is the ParticleEngine)
   false still allows pickup anims. keep lr + stack alignment around the call, continuation uses neither flags
   nor caller saved regs */
[[gnu::naked]] static void on_particle_tick() {
    __asm__ volatile(
        "ldrne r0, [r5, #0x644]\n"
        "push {r4, lr}\n"
        "beq 1f\n"
        "ldr r12, =%c0\n"
        "blx r12\n"
        "b 2f\n"
        "1:\n"
        "ldr r0, [r5, #0x644]\n"
        "bl pickup_tick_fast\n"
        "2:\n"
        "pop {r4, lr}\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_ParticleEngine_tick), "i"(SEAM_ClientInstance_particleTickResume));
}

/* entry at 0x0027FF08: r8 is ParticleEngine, replace the pickup loop and continue at the native tick epilogue, SP
   and callee-saved registers keep the native frame. r0-r3/r12/lr, flags, and caller-saved VFP registers are
   volatile */
[[gnu::naked]] static void on_pickup_loop() {
    __asm__ volatile(
        "mov r0, r8\n"
        "bl pickup_tick_fast\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ParticleEngine_tickFinish));
}

int pickup_tick_fast_install_hooks() {
    int result =
        hook_install_pair(&pickup_loop_hook, SEAM_ParticleEngine_pickupTick, on_pickup_loop, 0xE5980294u, 0xE5981290u);
    if (result) {
        return result;
    }
    return hook_install_pair(&particle_tick_hook, SEAM_ClientInstance_particleTickCall, on_particle_tick, 0x15950644u,
                             0x1B00B6BCu);
}
