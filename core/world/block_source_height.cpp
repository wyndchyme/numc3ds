#include "block_source_height.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "chunk/level_chunk_storage.h"

constinit static NuMC3DS_Hook allocated_height_hook{};

/* entry r0 is LevelChunk, return allocated height in r0, preserving
   r1-r4/r12/lr and aligned SP across lookup, flags follow the helper call ABI */
[[gnu::naked]] static void on_allocated_height() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "bl level_chunk_subchunk_count\n"
        "pop {r1-r4, r12, lr}\n"
        "lsl r0, r0, #4\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_BlockSource_getLoadedHeight_countResume));
}

int block_source_height_install_hooks() {
    return hook_install_pair(&allocated_height_hook, SEAM_BlockSource_getLoadedHeight_countHook, on_allocated_height,
                             0xE1D007BCu, 0xE1A00200u);
}
