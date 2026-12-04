#include "layer_random_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook random_hook{};

/* entry at 0x005C3318: r7 = Layer, r6 = signed limit
   loads the 64 bit state at Layer+0x10 into r4/r5, continues with signed remainder in r2
   keeps r4/r5/r6/r7 for the native advance, clobbers r0-r3/r12/lr + flags, SP unchanged */
[[gnu::naked]] static void next_random_power_of_two() {
    __asm__ volatile(
        "ldrd r4, r5, [r7, #0x10]\n"
        "cmp r6, #0\n"
        "ble 1f\n"
        "sub r2, r6, #1\n"
        "tst r6, r2\n"
        "bne 1f\n"
        "mov r0, r4, lsr #24\n"
        "orr r0, r0, r5, lsl #8\n"
        "and r2, r0, r2\n"
        "ldr pc, =%c0\n"
        "1:\n"
        "mov r2, r6\n"
        "mov r3, r6, asr #31\n"
        "mov r12, r4, lsr #24\n"
        "mov r1, r5, asr #24\n"
        "orr r0, r12, r5, lsl #8\n"
        "ldr r12, =%c1\n"
        "blx r12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Layer_nextRandomContinue), "i"(SEAM_Sdk_signedDivide64));
}

int layer_random_fast_install_hooks() {
    return hook_install_pair(&random_hook, SEAM_Layer_nextRandomHook, next_random_power_of_two, 0xE1A02001u,
                             0xE1C741D0u);
}
