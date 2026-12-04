#include "random_bound_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* random::nextInt has already rejected zero and advanced its generator
   this call site consumes only the remainder in r1. r0/r2 and flags are volatile */
[[gnu::naked]] static void bounded_remainder() {
    __asm__ volatile(
        "sub r2, r1, #1\n"
        "tst r1, r2\n"
        "andeq r1, r0, r2\n"
        "bxeq lr\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Sdk_unsignedDivideModulo));
}

int random_bound_fast_install_hooks() {
    return hook_manager_patch_call(SEAM_Random_nextIntBound_remainderCall, 0xEBF38621u,
                                   reinterpret_cast<unsigned>(bounded_remainder));
}
