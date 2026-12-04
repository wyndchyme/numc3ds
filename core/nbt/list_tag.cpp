#include "list_tag.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook count_hook{};

/* MCPE ListTag::load iterates only positive lengths. r0 is the decoded signed
   count, the continuation compares r7/r6 before clearing the old list */
[[gnu::naked]] static void loaded_count() {
    __asm__ volatile(
        "cmp r0, #0\n"
        "movge r9, r0\n"
        "movlt r9, #0\n"
        "add r10, r5, #4\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ListTag_loadedCountResume));
}

int list_tag_install() {
    return hook_install_pair(&count_hook, SEAM_ListTag_loadedCountHook, loaded_count, 0xE1A09000u, 0xE285A004u);
}
