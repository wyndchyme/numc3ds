#include "runtime_lighting_pending.h"
#include "../../seams.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook construct_hook{}, insert_hook{}, copy_hook{}, add_hook{};
constinit static NuMC3DS_Hook destroy_all_hook{}, destroy_range_hook{}, destroy_one_hook{};
constinit static NuMC3DS_Hook scan_hook{}, empty_hook{};

/* entry r4 is the pending map and SP+8 holds its key, return the
   inserted node in r0/r2, preserving r12/lr and aligned SP around insertion */
[[gnu::naked]] static void on_insert_pending_chunk() {
    __asm__ volatile(
        "mov r0, r4\n"
        "add r1, sp, #8\n"
        "push {r12, lr}\n"
        "bl runtime_lighting_pending_insert\n"
        "pop {r12, lr}\n"
        "mov r2, r0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RuntimeLightingManager_add_chunkResume));
}

/* entry r0-r3 and [SP] are native node-insertion arguments, rebuild its 40-byte saved-register frame, keep arguments
   in r10/r4/r11/r5/r7, and return allocation in r6 with r8 = 0 for the native continuation */
[[gnu::naked]] static void on_insert_node() {
    __asm__ volatile(
        "push {r3-r11, lr}\n"
        "mov r5, r3\n"
        "mov r4, r1\n"
        "mov r11, r2\n"
        "mov r10, r0\n"
        "ldr r7, [sp, #40]\n"
        "mov r0, r4\n"
        "mov r1, r7\n"
        "bl runtime_lighting_pending_create_node\n"
        "mov r6, r0\n"
        "mov r8, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RuntimeLightingManager_insertNode_allocationResume));
}

/* entry uses the native destruction frame, return section count
   16 in r3 and node payload offset 12 in r2, flags and SP are unchanged */
[[gnu::naked]] static void on_destroy_all_count() {
    __asm__ volatile(
        "mov r3, #16\n"
        "mov r2, #12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RuntimeLightingManager_destroyAll_countResume));
}

/* entry uses the native destruction frame, return section count
   16 in r3 and node payload offset 12 in r2, flags and SP are unchanged */
[[gnu::naked]] static void on_destroy_range_count() {
    __asm__ volatile(
        "mov r3, #16\n"
        "mov r2, #12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RuntimeLightingManager_destroyRange_countResume));
}

/* entry uses the native destruction frame, return section count
   16 in r3 and node payload offset 12 in r2, flags and SP are unchanged */
[[gnu::naked]] static void on_destroy_one_count() {
    __asm__ volatile(
        "mov r3, #16\n"
        "mov r2, #12\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_RuntimeLightingManager_destroyOne_countResume));
}

/* entry r7 is unsigned section index, compare against 16 and
   select the native loop or completion path, preserving registers and SP */
[[gnu::naked]] static void on_scan_section_count() {
    __asm__ volatile(
        "cmp r7, #16\n"
        "ldrlo pc, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_RuntimeLightingManager_process_sectionLoop),
          "i"(SEAM_RuntimeLightingManager_process_sectionCountResume));
}

/* entry r0 is signed section index, compare against 16 and select
   the native loop or completion path, preserving registers and SP */
[[gnu::naked]] static void on_empty_section_count() {
    __asm__ volatile(
        "cmp r0, #16\n"
        "ldrlt pc, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_RuntimeLightingManager_empty_sectionLoop),
          "i"(SEAM_RuntimeLightingManager_empty_sectionCountResume));
}

int runtime_lighting_manager_install_hooks() {
    int result = hook_install_pair(&construct_hook, SEAM_RuntimeLightingManager_ctor,
                                   runtime_lighting_pending_construct, 0xE92D47F0u, 0xE24DD028u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&insert_hook, SEAM_RuntimeLightingManager_levelChunksToLight_insertNode, on_insert_node,
                               0xE92D4FF8u, 0xE1A05003u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&copy_hook, SEAM_RuntimeLightingManager_levelChunksToLight_copyTree,
                               runtime_lighting_pending_copy_tree, 0xE92D4FF8u, 0xE1B05001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&destroy_all_hook, SEAM_RuntimeLightingManager_destroyAll_countHook,
                               on_destroy_all_count, 0xE3A03008u, 0xE3A0200Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&destroy_range_hook, SEAM_RuntimeLightingManager_destroyRange_countHook,
                               on_destroy_range_count, 0xE3A03008u, 0xE3A0200Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&destroy_one_hook, SEAM_RuntimeLightingManager_destroyOne_countHook,
                               on_destroy_one_count, 0xE3A03008u, 0xE3A0200Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&scan_hook, SEAM_RuntimeLightingManager_process_sectionCountHook, on_scan_section_count,
                               0xE3570008u, 0x3AFFFF38u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&empty_hook, SEAM_RuntimeLightingManager_empty_sectionCountHook, on_empty_section_count,
                               0xE3500008u, 0xBAFFFFF4u);
    if (result) {
        return result;
    }
    return hook_install_pair(&add_hook, SEAM_RuntimeLightingManager_add_chunkHook, on_insert_pending_chunk, 0xE28D7F56u,
                             0xE3A01060u);
}
