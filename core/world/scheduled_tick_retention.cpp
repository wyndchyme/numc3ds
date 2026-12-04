#include "scheduled_tick_retention.h"
#include "../hook_manager.h"
#include "../internal.h"
#include "../seams.h"

namespace {
constinit NuMC3DS_Hook readiness_hook{};

// native scheduler: r6 queue, r4 BlockPos, r5 delay, r0 area readiness
// a chunk keeps its delayed ticks while unavailable, immediate ticks still require readiness
__attribute__((naked)) void retain_owned_tick() {
    asm volatile(
        "push {r1, r2}\n"
        "cmp r0, #0\n"
        "bne 1f\n"
        "cmp r5, #0\n"
        "blt 1f\n"
        "ldr r1, [r6]\n"
        "cmp r1, #0\n"
        "beq 1f\n"
        "ldr r2, [r4]\n"
        "asr r2, r2, #4\n"
        "ldr r1, [r1, #0x20]\n"
        "cmp r1, r2\n"
        "bne 1f\n"
        "ldr r1, [r6]\n"
        "ldr r2, [r4, #8]\n"
        "asr r2, r2, #4\n"
        "ldr r1, [r1, #0x24]\n"
        "cmp r1, r2\n"
        "moveq r0, #1\n"
        "1: pop {r1, r2}\n"
        "cmp r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ScheduledBlockTickQueue_afterReadiness));
}
}  // namespace

int scheduled_tick_retention_install() {
    return hook_install_pair(&readiness_hook, SEAM_ScheduledBlockTickQueue_readiness,
                             reinterpret_cast<void *>(retain_owned_tick), 0xE3500000u, 0xE320F000u);
}
