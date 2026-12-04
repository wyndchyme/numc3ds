#include "tree_corner_parity.h"

#include "../../hook_manager.h"
#include "../../seams.h"

/* both games test the remainder of one random value divided by two for
   non-top leaf corners, return the exact quotient/remainder pair in the ARM
   ABI registers without calling the general unsigned divide helper */
[[gnu::naked]] static void leaf_corner_remainder() {
    __asm__ volatile(
        "and r1, r0, #1\n"
        "mov r0, r0, lsr #1\n"
        "bx lr\n");
}

int tree_corner_parity_install_hooks() {
    return hook_manager_patch_call(SEAM_TreeFeature_leafCornerRemainderCall, 0xEBF14BF6u,
                                   reinterpret_cast<u32>(leaf_corner_remainder));
}
