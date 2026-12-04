#include "game_views.h"
#include "world_limits.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../world_rules.h"

constinit static NuMC3DS_Hook chunk_source_hook{}, collision_tail_hook{};

[[gnu::used, gnu::noinline]] static int has_finite_bounds(const LevelView *level) asm("has_finite_bounds");
[[gnu::used, gnu::noinline]] static int has_finite_bounds(const LevelView *level) {
    return !world_is_infinite(level->data.world_size, level->data.generator);
}

/* entry r4 is Dimension, preserve core volatile registers, CPSR,
   and SP across the finite-bounds query on Dimension+0x10, finite worlds resume
   with r6 = r8 and r0 = 0x4C, Infinite worlds skip the limit source */
[[gnu::naked]] static void on_chunk_source() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r0, cpsr\n"
        "push {r0, r1}\n"
        "ldr r0, [r4, #0x10]\n"
        "bl has_finite_bounds\n"
        "cmp r0, #0\n"
        "beq 1f\n"
        "pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "mov r6, r8\n"
        "mov r0, #0x4c\n"
        "ldr pc, =%c0\n"
        "1: pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Dimension_init_worldLimitResume), "i"(SEAM_Dimension_init_blockSourceResume));
}

/* entry [SP+0x90] is BlockSource, whose +0x14 field is Dimension
   preserve volatile core registers, CPSR, and SP across the bounds query, finite
   worlds reload Dimension in r0, Infinite worlds take the native return path */
[[gnu::naked]] static void on_collision_tail() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r0, cpsr\n"
        "push {r0, r1}\n"
        "ldr r0, [sp, #0xb0]\n"
        "ldr r0, [r0, #0x14]\n"
        "ldr r0, [r0, #0x10]\n"
        "bl has_finite_bounds\n"
        "cmp r0, #0\n"
        "beq 1f\n"
        "pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr r0, [sp, #0x90]\n"
        "ldr r0, [r0, #0x14]\n"
        "ldr pc, =%c0\n"
        "1: pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_BlockSource_fetchAABBs_worldBorderResume), "i"(SEAM_BlockSource_fetchAABBs_return));
}

int world_limits_install_hooks() {
    int result = hook_install_pair(&chunk_source_hook, SEAM_Dimension_init_worldLimitHook, on_chunk_source, 0xE1A06008u,
                                   0xE3A0004Cu);
    if (result) {
        return result;
    }
    return hook_install_pair(&collision_tail_hook, SEAM_BlockSource_fetchAABBs_worldBorderHook, on_collision_tail,
                             0xE59D0090u, 0xE5900014u);
}
