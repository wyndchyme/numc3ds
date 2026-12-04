#include "climate_edge_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook climate_seed_hook{};

/* entry at 0x001BA950: r4/r5 = cell indices, r6 = width, [SP+0x1C] = height
   r0-r3 + stack args already set for initRandom
   seed the final cell then reload r0 from SP+0x18 for the continuation
   keeps SP and r4-r11, clobbers the native call's volatiles + flags */
[[gnu::naked]] static void initialize_final_climate_cell() {
    __asm__ volatile(
        "add r12, r4, #1\n"
        "cmp r12, r6\n"
        "bne 1f\n"
        "ldr r12, [sp, #0x1c]\n"
        "sub r12, r12, #1\n"
        "cmp r5, r12\n"
        "bne 1f\n"
        "ldr r12, =%c0\n"
        "blx r12\n"
        "1:\n"
        "ldr r0, [sp, #0x18]\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_Layer_initRandom), "i"(SEAM_AddEdgeLayer_climateSeedResume));
}

int climate_edge_fast_install_hooks() {
    return hook_install_pair(&climate_seed_hook, SEAM_AddEdgeLayer_climateSeedHook, initialize_final_climate_cell,
                             0xEB10221Du, 0xE59D0018u);
}
