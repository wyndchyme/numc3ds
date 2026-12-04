#include "chunk_inflate_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook prepare_hook{}, commit_hook{}, error_hook{};

/* entry at 0x003DDE44: r2 -> stream.next_out, r5 = scratch buf, r11 = capacity, r9 = dest gstd::string
   its rep header has refs/capacity/length at -12/-8/-4. stream at SP+0x10, SP+0x0C holds a borrowed out pointer
   till the compressed string is cleared. exit sets r0 = stream, r1 = 0
   clobbers r3/r12 + flags, keeps r2/r5/r9/r11 */
[[gnu::naked]] static void prepare_output() {
    __asm__ volatile(
        "mov r3, #0\n"
        "str r3, [sp, #0xc]\n"
        "stm r2, {r5, r11}\n"
        "cmp r5, #0\n"
        "beq 1f\n"
        "ldr r3, [r9]\n"
        "ldr r12, [r3, #-12]\n"
        "add r12, r12, #1\n"
        "cmp r12, #1\n"
        "bhi 1f\n"
        "ldr r12, [r3, #-8]\n"
        "ldr r1, [r3, #-4]\n"
        "cmp r12, r1\n"
        "bcc 1f\n"
        "sub r12, r12, r1\n"
        "cmp r12, r11\n"
        "bcc 1f\n"
        "add r3, r3, r1\n"
        "str r3, [sp, #0xc]\n"
        "str r3, [r2]\n"
        "1:\n"
        "mov r1, #0\n"
        "add r0, sp, #0x10\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ChunkRecord_inflatePrepareResume));
}

/* entry at 0x003DDEAC: r0 = dest string, r1 = existing len, r2 = 0, r3 = scratch data, [SP] = bytes produced
   SP+0x0C is the borrowed out pointer. commit updates length/terminator or calls replace
   exit reloads r0 from SP+0x20, uses the native call's volatiles */
[[gnu::naked]] static void commit_output() {
    __asm__ volatile(
        "ldr r12, [sp, #0xc]\n"
        "cmp r12, #0\n"
        "beq 1f\n"
        "ldr r12, [sp]\n"
        "cmp r12, #0\n"
        "beq 1f\n"
        "add r1, r1, r12\n"
        "ldr r3, [r0]\n"
        "str r1, [r3, #-4]\n"
        "mov r2, #0\n"
        "strb r2, [r3, r1]\n"
        "b 2f\n"
        "1:\n"
        "ldr r12, =%c0\n"
        "blx r12\n"
        "2:\n"
        "ldr r0, [sp, #0x20]\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_StdString_replaceCstrRange), "i"(SEAM_ChunkRecord_inflateCommitResume));
}

/* entry: SP+0x0C is the borrowed append position and SP+0x10 is the
   inflate stream, restore the original terminator before inflateEnd, its result
   stays in r0 for the error continuation, uses the native call's volatile registers */
[[gnu::naked]] static void restore_output_on_error() {
    __asm__ volatile(
        "ldr r0, [sp, #0xc]\n"
        "cmp r0, #0\n"
        "movne r1, #0\n"
        "strneb r1, [r0]\n"
        "add r0, sp, #0x10\n"
        "ldr r12, =%c0\n"
        "blx r12\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_nncxZlib_inflateEnd), "i"(SEAM_ChunkRecord_inflateErrorResume));
}

int chunk_inflate_fast_install_hooks() {
    int result =
        hook_install_pair(&prepare_hook, SEAM_ChunkRecord_inflatePrepareHook, prepare_output, 0xE28D0010u, 0xE8820820u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&commit_hook, SEAM_ChunkRecord_inflateCommitHook, commit_output, 0xFAF48C9Bu, 0xE59D0020u);
    if (result) {
        return result;
    }
    return hook_install_pair(&error_hook, SEAM_ChunkRecord_inflateErrorHook, restore_output_on_error, 0xE28D0010u,
                             0xEB0F972Cu);
}
