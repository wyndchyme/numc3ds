#include "chat_messages.h"
#include "native_packet_views.h"
#include "../../internal.h"
#include "../../hook_manager.h"
#include "../../ui/screens/chat/chat_ui.h"
#include "../../settings/gui_layout.h"

constinit static NuMC3DS_Hook receive_hook{};
using ReceiveTextFn = void (*)(void *, void *, void *);

static void on_receive_text(void *handler, void *sender, void *packet) {
    /* server settings messages (see gui_layout.h) never reach chat */
    if (packet && gui_layout_server_message(static_cast<NativeTextPacketView *>(packet)->message)) {
        return;
    }
    /* the native handler has no display branch for TextPacket::Chat (1) */
    if (packet && static_cast<NativeTextPacketView *>(packet)->type == 1) {
        const char *source = static_cast<NativeTextPacketView *>(packet)->source;
        const char *message = static_cast<NativeTextPacketView *>(packet)->message;
        chat_ui_receive_message(source, message);
        return;
    }
    reinterpret_cast<ReceiveTextFn>(receive_hook.trampoline)(handler, sender, packet);
}

int chat_messages_install() {
    return hook_install_pair(&receive_hook, SEAM_ClientNetworkHandler_handleTextPacket, on_receive_text, 0xE92D40F8u,
                             0xE1A05000u);
}
