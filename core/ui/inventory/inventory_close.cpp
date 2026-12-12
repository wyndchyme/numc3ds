#include "inventory_close.h"
#include "inventory_reopen.h"
#include "hook_manager.h"
#include "state.h"
#include "../../network/session/transport_selector.h"
#include "../../../diagnostics/inventory_close_trace.h"

enum : u32 {
    PACKET_PRIORITY_RELIABILITY = 0x0102u, /* priority 2, reliability 1, as LocalPlayer::closeContainer sends it */
    PLAYER_INVENTORY_WINDOW = 0,
    PACKET_SENDER_SEND_SLOT = 0x8 / sizeof(void *),
};

/* ScreenStack +18: pops scheduled for its next processPendingRequests */
struct ScreenStackPopsView {
    u8 reserved00[0x18];
    int pending_pops;
};

/* the pops the server's ContainerClose scheduled on the game's screen stack, not yet processed */
constinit static int server_pops{};
constinit static NuMC3DS_Hook server_close_hook{};

static ScreenStackPopsView *game_screen_stack() {
    void *game = s->host.minecraft_game;
    return game ? *reinterpret_cast<ScreenStackPopsView **>(static_cast<u8 *>(game) +
                                                            SEAM_MinecraftGame_screenStackOffset)
                : nullptr;
}

/* LegacyClientNetworkHandler::handle(ContainerClosePacket) pops the top screen only when the player has a live
   container manager, so the pops it adds are counted instead of assumed */
static void on_server_close(void *handler, const void *source, const void *packet) {
    ScreenStackPopsView *stack = game_screen_stack();
    int before = stack ? stack->pending_pops : 0;
    (reinterpret_cast<void (*)(void *, const void *, const void *)>(server_close_hook.trampoline))(handler, source,
                                                                                                    packet);
    if (stack && stack->pending_pops > before) {
        server_pops += stack->pending_pops - before;
    }
}

static int send_inventory_close() {
    void *game = s->host.minecraft_game;
    void *player = game ? reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game) : nullptr;
    void *sender =
        player ? *reinterpret_cast<void **>(static_cast<u8 *>(player) + SEAM_Entity_packetSenderOffset) : nullptr;
    if (!sender || !*static_cast<void ***>(sender)) {
        return 0;
    }
    /* ContainerClosePacket: vtable, priority and reliability bytes, then the window id byte */
    const u32 packet[2] = {SEAM_ContainerClosePacket_vtable, PACKET_PRIORITY_RELIABILITY | (PLAYER_INVENTORY_WINDOW << 16)};
    reinterpret_cast<void (*)(void *, const void *)>((*static_cast<void ***>(sender))[PACKET_SENDER_SEND_SLOT])(sender,
                                                                                                               packet);
    return 1;
}

void inventory_close_before_pops(const void *stack, const UiShared *begin, const UiShared *end, int pops,
                                 bool pushes_pending) {
    if (pops <= 0 || stack != game_screen_stack()) {
        return;
    }
    const bool by_server = server_pops > 0;
    server_pops = 0;
    /* a replacement push means the stack is swapped as a whole (dimension change, disconnect), not closed */
    if (by_server || pushes_pending || transport_selector_kind() != TRANSPORT_IP) {
        return;
    }
    for (const UiShared *entry = end; pops > 0 && entry != begin; pops--) {
        --entry;
        if (entry->object && inventory_is_player_inventory_screen(*static_cast<const u32 *>(entry->object))) {
            int sent = send_inventory_close();
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_inventory_close(PLAYER_INVENTORY_WINDOW, sent));
            return;
        }
    }
}

int inventory_close_install() {
    return hook_install_pair(&server_close_hook, SEAM_ClientNetworkHandler_handleContainerClosePacket, on_server_close,
                             0xE92D41F0u, 0xE1A04000u);
}
