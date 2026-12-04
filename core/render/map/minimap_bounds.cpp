#include "minimap_bounds.h"
#include "game_views.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../world/world_rules.h"

constinit static NuMC3DS_Hook mansion_hook{}, stronghold_hook{};

[[gnu::used, gnu::noinline]] static int finite_map_world(const LevelView *level) asm("finite_map_world");
[[gnu::used, gnu::noinline]] static int finite_map_world(const LevelView *level) {
    return !world_is_infinite(level->data.world_size, level->data.generator);
}

/* both sites follow a successful structure lookup. r6 is Level+0x1000
   the finite path keeps the native comparison and its two continuations */
#define MAP_BOUND_HOOK(name, comparison, within, outside, store) \
    [[gnu::naked]] static void name() {                      \
        __asm__ volatile(                                        \
            "push {r0-r3, r12, lr}\n"                            \
            "vpush {d0-d7}\n"                                    \
            "sub r0, r6, #0x1000\n"                              \
            "bl finite_map_world\n"                              \
            "cmp r0, #0\n"                                       \
            "beq 1f\n"                                           \
            "vpop {d0-d7}\n"                                     \
            "pop {r0-r3, r12, lr}\n" comparison                  \
            "\n"                                                 \
            "ldrgt pc, =%c1\n"                                   \
            "ldr pc, =%c0\n"                                     \
            "1: vpop {d0-d7}\n"                                  \
            "pop {r0-r3, r12, lr}\n"                             \
            "mov r0, #1\n"                                       \
            "ldr pc, =%c2\n"                                     \
            :                                                    \
            : "i"(within), "i"(outside), "i"(store));            \
    }

MAP_BOUND_HOOK(mansion_bounds, "cmp r3, r9", SEAM_Map_mansionBoundsResume, SEAM_Map_mansionOutside,
               SEAM_Map_mansionStoreVisibility)
MAP_BOUND_HOOK(stronghold_bounds, "cmp r3, r5", SEAM_Map_strongholdBoundsResume, SEAM_Map_strongholdOutside,
               SEAM_Map_strongholdStoreVisibility)

int minimap_bounds_install() {
    int result = hook_install_pair(&mansion_hook, SEAM_Map_mansionBoundsHook, mansion_bounds, 0xE1530009u, 0xCA000014u);
    if (!result) {
        result = hook_install_pair(&stronghold_hook, SEAM_Map_strongholdBoundsHook, stronghold_bounds, 0xE1530005u,
                                   0xCA000014u);
    }
    return result;
}
