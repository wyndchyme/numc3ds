#include "chunk_preparation_priority.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/chunk_pipeline_trace.h"
#include "chunk_preparation_progress.h"

constinit static NuMC3DS_Hook decoration_priority_hook{}, lighting_priority_hook{};

/* preparation keeps the native distance-based score ahead of generation's
   +32 bias, ready meshes keep their separate block-distance priorities */
/* entry r8 is LevelChunk and r0 is the native distance priority
   preserve volatile core registers and APSR around progress reporting with aligned
   SP, then return r5 = priority and r0 = worker group zero */
[[gnu::naked]] static void on_decoration_priority() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r3, apsr\n"
        "push {r3, r4}\n"
        "mov r0, r8\n"
        "bl chunk_preparation_progress_decoration_queued\n"
        "mov r0, #0\n"
        "bl chunk_pipeline_trace_preparation_queue\n"
        "pop {r3, r4}\n"
        "msr apsr_nzcvq, r3\n"
        "pop {r0-r3, r12, lr}\n"
        "mov r5, r0\n"
        "mov r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ChunkSource_decorationPriorityResume));
}

/* entry r0 is the native distance priority, preserve volatile core
   registers and APSR around reporting with aligned SP, then return r4 = original
   r0 and r0 = worker group zero */
[[gnu::naked]] static void on_lighting_priority() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r3, apsr\n"
        "push {r3, r4}\n"
        "mov r0, #1\n"
        "bl chunk_pipeline_trace_preparation_queue\n"
        "pop {r3, r4}\n"
        "msr apsr_nzcvq, r3\n"
        "pop {r0-r3, r12, lr}\n"
        "mov r4, r0\n"
        "mov r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ChunkSource_lightingPriorityResume));
}

int chunk_preparation_priority_install() {
    int result = hook_install_pair(&decoration_priority_hook, SEAM_ChunkSource_decorationPriorityHook,
                                   on_decoration_priority, 0xE2805040u, 0xE3A00000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&lighting_priority_hook, SEAM_ChunkSource_lightingPriorityHook, on_lighting_priority,
                             0xE2804040u, 0xE3A00000u);
}
