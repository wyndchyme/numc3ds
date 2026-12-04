#include "stronghold_region.h"
#include "../storage/world_settings.h"
#include "../../hook_manager.h"
#include "../../seams.h"

static_assert(WORLD_SIZE_INFINITE == 4 && GENERATOR_LEGACY == 0);
constinit static NuMC3DS_Hook roll_radius_hook{};

/* entry r6 is the embedded stronghold feature. r0/r1 contain squared radius/distance
   preserve every general register and return flags from the selected comparison */
[[gnu::naked]] static void on_stronghold_roll_radius() {
    __asm__ volatile(
        "push {r2, r3}\n"
        "ldr r2, [r6, #-0x110]\n"
        "ldrb r3, [r2, #0x160]\n"
        "cmp r3, #4\n"
        "bne 1f\n"
        "ldr r2, [r2, #0x164]\n"
        "cmp r2, #0\n"
        "beq 1f\n"
        "pop {r2, r3}\n"
        "cmp r0, r1\n"
        "ldrhi pc, =%c1\n"
        "ldr pc, =%c0\n"
        "1: pop {r2, r3}\n"
        "cmp r0, r1\n"
        "ldrgt pc, =%c1\n"
        "ldr pc, =%c0\n"
        : : "i"(SEAM_StrongholdFeature_rollRadiusResume), "i"(SEAM_StrongholdFeature_rollRadiusReject));
}

int stronghold_region_install() {
    return hook_install_pair(&roll_radius_hook, SEAM_StrongholdFeature_rollRadiusHook, on_stronghold_roll_radius,
                             0xE1500001u, 0xCA000074u);
}
