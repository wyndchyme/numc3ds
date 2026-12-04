#include "../../seams.h"
#include "title_service.h"
#include "hook_manager.h"
#include "rt.h"

constinit static NuMC3DS_Hook packet_hook{};

static void on_title_packet(void *handler, const void *sender, const void *packet) {
    (reinterpret_cast<void (*)(void *, const void *, const void *)>(packet_hook.trampoline))(handler, sender, packet);
    /* SetTitlePacket layout from the game's read/write and client handler, capture each operation separately so
       native HUD listener order doesn't matter */
    const u8 *p = static_cast<const u8 *>(packet);
    title_service_handle_packet(*reinterpret_cast<const int *>(p + 8), *reinterpret_cast<const char *const *>(p + 12),
                                *reinterpret_cast<const int *>(p + 16), *reinterpret_cast<const int *>(p + 20),
                                *reinterpret_cast<const int *>(p + 24));
}

int title_service_install_hooks() {
    return hook_install_pair(&packet_hook, SEAM_ClientNetworkHandler_handleSetTitlePacket, on_title_packet, 0xE92D4030u,
                             0xE24DD00Cu);
}
