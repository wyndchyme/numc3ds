#include "render_chunk_visibility.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook uncached_hook{}, dirty_hook{}, pending_hook{};

/* r4 = traversal, r5 = its visibility cache entry, r8 = cache grid. native stack has X/Z at +8/+12 and incoming
   face at +20. stamp unpublished meshes w/ location + visit data so dedup, frustum, radius and path cost limits bound them */
[[gnu::used, gnu::naked]] static void on_unknown_visibility() asm("on_unknown_visibility");
[[gnu::used, gnu::naked]] static void on_unknown_visibility() {
    __asm__ volatile(
        "mvn r0, #0\n"
        "str r0, [sp, #0x14]\n"
        "ldrb r0, [r8, #0x10]\n"
        "ldrd r2, r3, [sp, #8]\n"
        "asr r2, r2, r0\n"
        "asr r3, r3, r0\n"
        "and r2, r2, #1\n"
        "and r3, r3, #1\n"
        "mov r0, #0x12\n"
        "orr r0, r0, r2, lsl #2\n"
        "orr r0, r0, r3, lsl #3\n"
        "strb r0, [r5, #6]\n"
        "ldrb r0, [r4, #0x854]\n"
        "strb r0, [r5, #7]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_visibilityNeighbors));
}

/* entry Z marks an unpublished mesh, branch with the native frame
   intact to the shared visibility fallback or the uncached continuation */
[[gnu::naked]] static void on_uncached_mesh() {
    __asm__ volatile(
        "beq on_unknown_visibility\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_unpublishedUncachedResume));
}

/* entry Z marks an unpublished mesh, branch with the native frame
   intact to the shared visibility fallback or the dirty continuation */
[[gnu::naked]] static void on_dirty_mesh() {
    __asm__ volatile(
        "beq on_unknown_visibility\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_unpublishedDirtyResume));
}

/* entry Z marks an unpublished mesh, branch with the native frame
   intact to the shared visibility fallback or the pending continuation */
[[gnu::naked]] static void on_pending_mesh() {
    __asm__ volatile(
        "beq on_unknown_visibility\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_unpublishedPendingResume));
}

int render_chunk_visibility_install_hooks() {
    int result = hook_install_pair(&uncached_hook, SEAM_LevelBuilder_unpublishedUncachedHook, on_uncached_mesh,
                                   0xE320F000u, 0x0A000301u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&dirty_hook, SEAM_LevelBuilder_unpublishedDirtyHook, on_dirty_mesh, 0xE320F000u, 0x0A000186u);
    if (result) {
        return result;
    }
    return hook_install_pair(&pending_hook, SEAM_LevelBuilder_unpublishedPendingHook, on_pending_mesh, 0xE320F000u,
                             0x0A000170u);
}
