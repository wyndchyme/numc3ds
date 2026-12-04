#include "../seams.h"
#include "map_shading.h"
#include "../internal.h"

constinit static NuMC3DS_Hook row_hook{};
constinit static NuMC3DS_Hook chunk_hook{}, elevation_hook{};

/* entry: r0 is the sampled chunk, keep it in r5, a missing chunk sets
   s21 (previous height) to -1 and skips the row, SP is unchanged, flags are volatile */
[[gnu::naked]] static void sample_chunk() {
    __asm__ volatile(
        "movs r5, r0\n"
        "bne 1f\n"
        "ldr r0, =0xBF800000\n"
        "vmov s21, r0\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_nextRow) "\n"
        "1: ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_chunkResume) "\n");
}

/* entry: s20 is current height and s21 is preceding height, with -1
   marking a gap, return slope in s1 and reload r0 from SP+0xCC, core registers
   other than r0 and the native frame remain intact, flags are volatile */
[[gnu::naked]] static void sample_elevation() {
    /* a missing predecessor gives a neutral slope, continue sampling so the
       first valid pixel after a gap can still be painted */
    __asm__ volatile(
        "vcmp.f32 s21, #0.0\n"
        "vmrs APSR_nzcv, FPSCR\n"
        "bge 1f\n"
        "vmov.f32 s21, s20\n"
        "1:\n"
        "vsub.f32 s1, s20, s21\n"
        "ldr r0, [sp, #0xcc]\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_elevationResume) "\n");
}

/* entry: SP+0x1C holds the row, SP+0x98 marks valid sampling, and
   SP+0x28..0x34 hold bounds, invalid samples set s21 to -1 and skip the row
   preserve r2/r3 and SP, the row continuation consumes the comparison flags */
[[gnu::naked]] static void map_shading_row() {
    /* row -1 gives row 0 its preceding height, invalid samples discard that height */
    __asm__ volatile(
        "ldr r0, [sp, #0x1c]\n"
        "ldr r1, [sp, #0x98]\n"
        "cmp r1, #0\n"
        "beq 1f\n"
        "push {r2,r3}\n"
        "ldr r1, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_defaultBounds) "\n"
        "ldr r2, [sp, #0x30]\n"
        "ldr r3, [r1]\n"
        "cmp r2, r3\n"
        "ldreq r2, [sp, #0x34]\n"
        "ldreq r3, [r1, #4]\n"
        "cmpeq r2, r3\n"
        "ldreq r2, [sp, #0x38]\n"
        "ldreq r3, [r1, #8]\n"
        "cmpeq r2, r3\n"
        "ldreq r2, [sp, #0x3c]\n"
        "ldreq r3, [r1, #12]\n"
        "cmpeq r2, r3\n"
        "pop {r2,r3}\n"
        "beq 1f\n"
        "cmp r0, #0\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_rowResume) "\n"
        "1: ldr r0, =0xBF800000\n"
        "vmov s21, r0\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItem_updateMapData_nextRow) "\n");
}

int map_shading_install() {
    row_hook.target = SEAM_MapItem_updateMapData_rowHook;
    row_hook.expected[0] = 0xE59D001Cu;
    row_hook.expected[1] = 0xE3500000u;
    row_hook.replacement = reinterpret_cast<u32>(map_shading_row);
    int result = s->host.install_hook(&row_hook);
    if (result) {
        return result;
    }
    chunk_hook.target = SEAM_MapItem_updateMapData_chunkHook;
    chunk_hook.expected[0] = 0xE1B05000u;
    chunk_hook.expected[1] = 0x0A0002CCu;
    chunk_hook.replacement = reinterpret_cast<u32>(sample_chunk);
    result = s->host.install_hook(&chunk_hook);
    if (result) {
        return result;
    }
    elevation_hook.target = SEAM_MapItem_updateMapData_elevationHook;
    elevation_hook.expected[0] = 0xEE7A0A6Au;
    elevation_hook.expected[1] = 0xE59D00CCu;
    elevation_hook.replacement = reinterpret_cast<u32>(sample_elevation);
    return s->host.install_hook(&elevation_hook);
}
