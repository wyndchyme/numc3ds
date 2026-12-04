#include "player_entity_scan_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook scan_hook{};
/* Level_forEachPlayer invokes this carrier synchronously without copying it
   the original callback reads the two-word capture through carrier[0] */
[[gnu::used, gnu::noinline]] static void scan_players(void *player, const int *position) asm("scan_players");
[[gnu::used, gnu::noinline]] static void scan_players(void *player, const int *position) {
    void *capture[2] = {player, const_cast<int *>(position)};
    unsigned carrier[4] = {reinterpret_cast<unsigned>(capture), 0, 0,
                           SEAM_ServerPlayer_scanForNewEntities_playerCallback};
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(player);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_Level_forEachPlayer)(level, carrier);
}

/* entry at 0x001E765C: r6 = ServerPlayer, r8 -> its scan position
   saves r0-r3/r12/lr (24 byte push) around the sync callback, continues after the native capture's
   alloc/invoke/destroy. restores core regs + SP, flags + caller saved VFP are volatile */
[[gnu::naked]] static void on_scan_players() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r6\n"
        "mov r1, r8\n"
        "bl scan_players\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ServerPlayer_scanForNewEntities_captureResume));
}

int player_entity_scan_fast_install() {
    return hook_install_pair(&scan_hook, SEAM_ServerPlayer_scanForNewEntities_captureHook, on_scan_players, 0xE59F1074u,
                             0xE28D4018u);
}
