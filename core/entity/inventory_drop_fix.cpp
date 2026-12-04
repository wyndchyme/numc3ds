#include "inventory_drop_fix.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook drop_count_hook{};

/* dropSlot already resolved the slot and turned a 0 request into the whole stack
   r5 = container, r8 = slot index * 3, r7 = count. clamp before the dropped stack and source subtract use r7
   r0 is scratch */
[[gnu::naked]] static void on_drop_count() {
    __asm__ volatile(
        "ldr r0, [r5, #0x48]\n"
        "ldrb r0, [r0, r8, lsl #4]\n"
        "cmp r7, r0\n"
        "movhi r7, r0\n"
        "cmp r6, #0\n"
        "ldrne pc, =%c0\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_FillingContainer_dropSlot_remove), "i"(SEAM_FillingContainer_dropSlot_emit));
}

int inventory_drop_fix_install() {
    return hook_install_pair(&drop_count_hook, SEAM_FillingContainer_dropSlot_countHook, on_drop_count,
                             0xE3560000u, 0x1A000025u);
}
