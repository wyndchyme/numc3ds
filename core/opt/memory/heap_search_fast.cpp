#include "heap_search_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook free_search_hook{}, aligned_search_hook{};

/* the SDK still does the locking, list mutation, splitting and coalescing */
/* entry at 0x00123BD8: r2 = freed block, r3 -> free list head/tail
   returns to coalescing with r0 = predecessor, r1 = successor (or the end node on a direct coalesce branch)
   clobbers r12 + flags, SP unchanged */
[[gnu::naked]] static void find_free_neighbors() {
    __asm__ volatile(
        "ldr r1, [r3]\n"
        "cmp r1, #0\n"
        "beq 2f\n"
        "ldr r0, [r3, #4]\n"
        "cmp r2, r0\n"
        "ldrhi pc, =%c2\n"
        "sub r12, r0, r1\n"
        "add r12, r1, r12, lsr #1\n"
        "cmp r2, r12\n"
        "blo 2f\n"
        "mov r1, r0\n"
        "1:\n"
        "ldr r0, [r1, #8]\n"
        "cmp r2, r0\n"
        "movls r1, r0\n"
        "bls 1b\n"
        "ldr pc, =%c1\n"
        "2:\n"
        "mov r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_SdkHeap_freeSearchResume), "i"(SEAM_SdkHeap_coalesceNext), "i"(SEAM_SdkHeap_coalescePrevious));
}

/* entry at 0x0011256C: Z means r12 (current free node) is null
   r0 -> list head, r1 = selected node (starts null), r2 = alignment, r3 = rounded size, r6 = best size,
   r7 picks first fit. commit uses r1/r6/r8 as node/size/aligned payload, r9 = align mask
   clobbers r12/lr + flags, SP and r0/r2/r3/r7 stay live */
[[gnu::naked]] static void allocate_aligned4() asm("r12");
/* entry at 0x0011256C: Z means r12 (current free node) is null
   r0 -> list head, r1 = selected node (starts null), r2 = alignment, r3 = rounded size, r6 = best size,
   r7 picks first fit. commit uses r1/r6/r8 as node/size/aligned payload, r9 = align mask
   clobbers r12/lr + flags, SP and r0/r2/r3/r7 stay live */
[[gnu::naked]] static void allocate_aligned4() {
    __asm__ volatile(
        "mov r8, r1\n"
        "subne r9, r2, #1\n"
        "ldreq pc, =%c0\n"
        "cmp r2, #4\n"
        "ldrne pc, =%c1\n"
        "1:\n"
        "ldr lr, [r12, #4]\n"
        "cmp lr, r3\n"
        "cmpcs r6, lr\n"
        "bls 2f\n"
        "mov r1, r12\n"
        "mov r6, lr\n"
        "add r8, r12, #16\n"
        "cmp r7, #0\n"
        "ldrne pc, =%c2\n"
        "cmp lr, r3\n"
        "ldreq pc, =%c2\n"
        "2:\n"
        "ldr r12, [r12, #12]\n"
        "cmp r12, #0\n"
        "bne 1b\n"
        "ldr pc, =%c2\n"
        :
        : "i"(SEAM_SdkHeap_allocateFailed), "i"(SEAM_SdkHeap_forwardSearch), "i"(SEAM_SdkHeap_commitSelected));
}

int heap_search_fast_install_hooks() {
    int result = hook_install_pair(&free_search_hook, SEAM_SdkHeap_freeSearchHook, find_free_neighbors, 0xE5931000u,
                                   0xE3A00000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&aligned_search_hook, SEAM_SdkHeap_aligned4Hook, allocate_aligned4, 0xE1A08001u,
                             0x12429001u);
}
