#include "render_chunk_builder.h"
#include "chunk_layer_queue.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../world/chunk/level_chunk_storage.h"

constinit static NuMC3DS_Hook sky_section_hook{};
constinit static NuMC3DS_Hook builder_count_hook{};

/* old 3DS reserves fewer idle scratch buffers for its four deferred builders, native retry and
   immediate-builder ownership remain intact */
/* entry: r0 is the deferred-buffer count and r4 is the builder, store the adjusted count at r4+0x14 and return r1 =
   1, Clobbers r12 and flags */
[[gnu::naked]] static void on_builder_count() {
    __asm__ volatile(
        "ldr r1, =%c0\n"
        "ldr r1, [r1]\n"
        "ldr r12, =0xE3A08001\n"
        "cmp r1, r12\n"
        "bne 1f\n"
        "cmp r0, #4\n"
        "movgt r0, #4\n"
        "1:\n"
        "str r0, [r4, #0x14]\n"
        "mov r1, #1\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Old3DS_backgroundWorkerProcessor), "i"(SEAM_LevelBuilder_deferredBuilderCountResume));
}

/* entry: r5 is LevelChunk and r3 points to block position, return
   section in r8 and signed y in r1, preserve r0/r2/r3/r12/lr and SP across
   lookup, flags and caller-saved VFP registers are volatile */
[[gnu::naked]] static void on_sky_section() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r5\n"
        "ldrsh r1, [r3, #2]\n"
        "asr r1, r1, #4\n"
        "bl level_chunk_subchunk\n"
        "mov r8, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldrsh r1, [r3, #2]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RenderChunkBuilder_seesSkyDirectly_sectionResume));
}

/* rebuild regens the whole chunk's grass colors (GenerateRegion) on every section rebuild, then calls
   ensureBiomeColors which builds the same thing once per chunk. MCPE 1.1.5 and 1.2.13 only call the guarded
   once per chunk LevelChunk::updateCachedData */
static void skip_rebuild_grass_colors() {
}

int render_chunk_builder_install_hooks() {
    int result = chunk_layer_queue_install();
    if (result) {
        return result;
    }
    result = hook_install_pair(&builder_count_hook, SEAM_LevelBuilder_deferredBuilderCountHook, on_builder_count,
                               0xE5840014u, 0xE3A01001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&sky_section_hook, SEAM_RenderChunkBuilder_seesSkyDirectly_sectionHook, on_sky_section,
                               0xE595007Cu, 0xE1D310F2u);
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_RenderChunk_rebuildGrassColorsCall, 0xEBF8855Eu,
                                   reinterpret_cast<u32>(skip_rebuild_grass_colors));
}
