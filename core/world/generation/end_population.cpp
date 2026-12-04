#include "end_population.h"
#include "../storage/world_settings.h"
#include "../../hook_manager.h"
#include "../../seams.h"

static_assert(WORLD_SIZE_INFINITE == 4 && GENERATOR_LEGACY == 0);

constinit static NuMC3DS_Hook radius_hook{}, island_hook{}, gateway_box_hook{}, gateway_island_hook{};
constinit static NuMC3DS_Hook city_height_hook{}, landing_max_hook{}, tallest_height_hook{};
constinit static NuMC3DS_Hook gateway_spawn_load_hook{}, gateway_spawn_store_hook{};

/* the saved Infinite size is 4, legacy-generator worlds retain the limited rules
   each selection preserves r0-r2, SP and incoming flags before replaying its instructions */
#define END_WORLD_SELECT(level_load, limited, infinite) \
    "push {r0-r2}\n" \
    "mrs r2, cpsr\n" \
    level_load \
    "ldrb r1, [r0, #0x160]\n" \
    "cmp r1, #4\n" \
    "bne 1f\n" \
    "ldr r1, [r0, #0x164]\n" \
    "cmp r1, #0\n" \
    "beq 1f\n" \
    "msr cpsr_f, r2\n" \
    "pop {r0-r2}\n" \
    infinite \
    "b 2f\n" \
    "1: msr cpsr_f, r2\n" \
    "pop {r0-r2}\n" \
    limited \
    "2:\n"

[[gnu::naked]] static void on_population_radius() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r8, #8]\n",
            "asr r7, r0, #31\nrsbs r0, r0, #144\nrscs r0, r7, #0\nldrge pc, =%c1\n",
            "cmp r0, #4096\nldrls pc, =%c1\n")
        "ldr pc, =%c0\n"
        : : "i"(SEAM_EndPopulation_radiusResume), "i"(SEAM_EndPopulation_skipOuter));
}

[[gnu::naked]] static void on_island_height() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r8, #8]\n", "add r9, r0, #20\n", "add r9, r0, #55\n")
        "mov r1, #16\nldr pc, =%c0\n" : : "i"(SEAM_EndPopulation_islandHeightResume));
}

[[gnu::naked]] static void on_gateway_box() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r8, #0x10]\n", "mov r2, #64\n", "mov r2, #128\n")
        "str r4, [r7, #0xe30]\nldr pc, =%c0\n" : : "i"(SEAM_EndPopulation_gatewayBoxResume));
}

[[gnu::naked]] static void on_gateway_island() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r8, #0x10]\n", "mov r9, #40\n", "mov r9, #75\n")
        "mov r0, r5\nldr pc, =%c0\n" : : "i"(SEAM_EndPopulation_gatewayIslandResume));
}

[[gnu::naked]] static void on_city_height() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r8, #0x10]\n", "cmp r0, #20\n", "cmp r0, #60\n")
        "strltb r6, [r5, #0x30]\nldr pc, =%c0\n" : : "i"(SEAM_EndCityStart_minHeightResume));
}

[[gnu::naked]] static void on_landing_maximum() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r5, #4]\nldr r0, [r0, #0x10]\n",
            "mov r3, #63\n", "mov r3, #127\n")
        "str r1, [sp, #0xc4]\nldr pc, =%c0\n" : : "i"(SEAM_EndGateway_landingMaxResume));
}

[[gnu::naked]] static void on_tallest_height() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [sp, #0x2c]\nldr r0, [r0, #0x14]\nldr r0, [r0, #0x10]\n",
            "mov r7, #127\ncmp r0, #127\n", "mov r7, #255\ncmp r0, #255\n")
        "ldr pc, =%c0\n" : : "i"(SEAM_EndGateway_tallestHeightResume));
}

[[gnu::naked]] static void on_gateway_spawn_load() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r4]\nldr r0, [r0, #0xc]\n", "mov r0, #40\n", "mov r0, #75\n")
        "vcvt.f32.s32 s1, s1\nldr pc, =%c0\n" : : "i"(SEAM_EndFight_gatewaySpawnLoadResume));
}

[[gnu::naked]] static void on_gateway_spawn_store() {
    __asm__ volatile(
        END_WORLD_SELECT("ldr r0, [r4]\nldr r0, [r0, #0xc]\n", "mov r0, #40\n", "mov r0, #75\n")
        "str r0, [sp, #0xc]\nldr pc, =%c0\n" : : "i"(SEAM_EndFight_gatewaySpawnStoreResume));
}

int end_population_install() {
    int result = hook_install_pair(&radius_hook, SEAM_EndPopulation_radiusHook, on_population_radius,
                                   0xE1A07FC0u, 0xE2700090u);
    if (!result) {
        result = hook_install_pair(&island_hook, SEAM_EndPopulation_islandHeightHook, on_island_height,
                                   0xE2809014u, 0xE3A01010u);
    }
    if (!result) {
        result = hook_install_pair(&gateway_box_hook, SEAM_EndPopulation_gatewayBoxHook, on_gateway_box,
                                   0xE3A02040u, 0xE5874E30u);
    }
    if (!result) {
        result = hook_install_pair(&gateway_island_hook, SEAM_EndPopulation_gatewayIslandHook, on_gateway_island,
                                   0xE3A09028u, 0xE1A00005u);
    }
    if (!result) {
        result = hook_install_pair(&city_height_hook, SEAM_EndCityStart_minHeightHook, on_city_height,
                                   0xE3500014u, 0xB5C56030u);
    }
    if (!result) {
        result = hook_install_pair(&landing_max_hook, SEAM_EndGateway_landingMaxHook, on_landing_maximum,
                                   0xE3A0303Fu, 0xE58D10C4u);
    }
    if (!result) {
        result = hook_install_pair(&tallest_height_hook, SEAM_EndGateway_tallestHeightHook, on_tallest_height,
                                   0xE3A0707Fu, 0xE350007Fu);
    }
    if (!result) {
        result = hook_install_pair(&gateway_spawn_load_hook, SEAM_EndFight_gatewaySpawnLoadHook, on_gateway_spawn_load,
                                   0xE3A00028u, 0xEEF80AE0u);
    }
    return result ? result : hook_install_pair(&gateway_spawn_store_hook, SEAM_EndFight_gatewaySpawnStoreHook,
                                              on_gateway_spawn_store, 0xE3A00028u, 0xE58D000Cu);
}
