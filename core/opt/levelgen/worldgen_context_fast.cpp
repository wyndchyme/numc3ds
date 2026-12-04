#include "worldgen_context_fast.h"
#include "structure_test_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook capture_hook{}, loop_hook{};

/* LargeFeature::apply saves d8 and uses only s16, borrow s17 for the context returned by its first lookup, the
   native return restores the caller's d8 */
[[gnu::naked]] static void capture_context() {
    __asm__ volatile(
        "vmov s17, r0\n"
        "ldr r0, [r0, #0x30]\n"
        "add r1, r4, #0x800\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LargeFeature_contextCaptureResume));
}

/* loop body entry: r6/r5 = candidate chunk x/z, r4 = random, [SP+0x1C] = feature, r0-r3, r12, LR, flags are dead
   known fails jump to the loop increment. 4 structure predicates reseed before reading so the incoming seed is
   thrown away. other callbacks use the native reset */
[[gnu::naked]] static void loop_context() {
    __asm__ volatile(
        "ldr r0, [sp, #0x1c]\n"
        "mov r1, r4\n"
        "mov r2, r6\n"
        "mov r3, r5\n"
        "vmov r12, s17\n"
        "sub sp, sp, #8\n"
        "str r12, [sp]\n"
        "bl structure_test_fast_skip_candidate\n"
        "add sp, sp, #8\n"
        "cmp r0, #0\n"
        "ldrne pc, =%c8\n"
        "ldr r0, [sp, #0x1c]\n"
        "ldr r1, [r0]\n"
        "ldr r2, [r1, #0xc]\n"
        "ldr r3, =%c1\n"
        "cmp r2, r3\n"
        "bne 2f\n"
        "ldr r2, [r1, #0x1c]\n"
        "ldr r3, =%c2\n"
        "cmp r2, r3\n"
        "bne 2f\n"
        "ldr r2, [r1, #0x18]\n"
        "ldr r3, =%c3\n"
        "cmp r2, r3\n"
        "beq 1f\n"
        "ldr r3, =%c4\n"
        "cmp r2, r3\n"
        "beq 1f\n"
        "ldr r3, =%c5\n"
        "cmp r2, r3\n"
        "beq 1f\n"
        "ldr r3, =%c6\n"
        "cmp r2, r3\n"
        "bne 2f\n"
        "1: ldr pc, =%c7\n"
        "2:\n"
        "vmov r0, s17\n"
        "ldr r1, [sp, #8]\n"
        "ldr r0, [r0, #0x30]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LargeFeature_loopContextResume), "i"(SEAM_StructureFeature_generateAndCache),
          "i"(SEAM_StructureFeature_isFeatureChunk), "i"(SEAM_MineshaftFeature_isFeatureChunk),
          "i"(SEAM_VillageFeature_isFeatureChunk), "i"(SEAM_MonumentFeature_isFeatureChunk),
          "i"(SEAM_ScatteredFeature_isFeatureChunk), "i"(SEAM_LargeFeature_callbackSetup),
          "i"(SEAM_LargeFeature_callbackReturn));
}

/* GenerateAndCacheStructureAtChunk saves d8 at SP+0x18, then loads its
   coordinates into s16/s17, reuse the saved context only for apply's exact
   callback frame, other callers perform the native lookup */
[[gnu::naked]] static void structure_context() {
    __asm__ volatile(
        "ldr r1, [sp, #0x3c]\n"
        "ldr r2, =%c0\n"
        "cmp r1, r2\n"
        "ldreq r0, [sp, #0x1c]\n"
        "bxeq lr\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_LargeFeature_callbackReturn), "i"(SEAM_WorldgenThreadContext_getOrCreate));
}

int worldgen_context_fast_install() {
    int result = hook_install_pair(&capture_hook, SEAM_LargeFeature_contextCaptureHook, capture_context, 0xE5900030u,
                                   0xE2841B02u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&loop_hook, SEAM_LargeFeature_loopContextHook, loop_context, 0xE59D0024u, 0xE2800018u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_StructureFeature_contextLookupCall, 0xEB125130u,
                                   reinterpret_cast<unsigned>(structure_context));
}
