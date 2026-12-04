#include "mega_tree_clearance.h"
#include "../chunk/level_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook clearance_hook{};

/* entry r0 is the chunk and r1 is the signed block Y, the native frame and
   packed position in r2 remain live at both continuations */
[[gnu::naked]] static void on_clearance_section() {
    __asm__ volatile(
        "push {r1-r4, r12, lr}\n"
        "asr r1, r1, #4\n"
        "bl level_chunk_subchunk\n"
        "cmp r0, #0\n"
        "pop {r1-r4, r12, lr}\n"
        "ldrne pc, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_MegaTree_clearanceSectionPresent), "i"(SEAM_MegaTree_clearanceSectionMissing));
}

int mega_tree_clearance_install() {
    return hook_install_pair(&clearance_hook, SEAM_MegaTree_clearanceSectionHook, on_clearance_section, 0xE590007Cu,
                             0xE1A0C241u);
}
