#include "native_packet_views.h"
#include "../../../diagnostics/network/protocol_trace.h"
#include "protocol_override.h"
#include "protocol.h"
#include "client_chunk_radius.h"
#include "event_compat.h"
#include "../../../diagnostics/network_performance.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/multiplayer_sound_trace.h"
#include "../../../diagnostics/trade_trace.h"
#include "../../../diagnostics/world_join_trace.h"
#include "../auth/native_login.h"
#include "../auth/login_request.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../resourcepack/host_pack_peer.h"

enum {
    PACKET_VTBL_ID = 2,
};

using NetworkHandlerSendFn = void (*)(void *, void *, void *);
using LoginPacketWriteFn = void (*)(void *, void *, void *, void *);
using BinaryStreamWriteBigEndianIntFn = void (*)(void *, u32);
using BinaryStreamWriteByteFn = void (*)(void *, u32);
using BinaryStreamWriteStringFn = void (*)(void *, void *);
constinit static NuMC3DS_Hook network_handler_send_hook{};
constinit static NuMC3DS_Hook login_packet_write_hook{};
constinit static NativeGstdString *prepared_login_payload{};

static void on_network_handler_send(void *handler, void *identifier, void *packet) {
    NativeGstdString payload;
    int prepared = 0;

    if (!packet) {
        reinterpret_cast<NetworkHandlerSendFn>(network_handler_send_hook.trampoline)(handler, identifier, packet);
        return;
    }
    void **vtable = *static_cast<void ***>(packet);
    if (!vtable || !vtable[PACKET_VTBL_ID]) {
        reinterpret_cast<NetworkHandlerSendFn>(network_handler_send_hook.trampoline)(handler, identifier, packet);
        return;
    }
    u32 packet_id = reinterpret_cast<u32 (*)(void *)>(vtable[PACKET_VTBL_ID])(packet);
    if (!event_compat_can_send(handler, identifier, packet_id, packet)) {
        return;
    }
    network_performance_packet(packet_id);
    multiplayer_sound_trace_sent(packet_id, packet);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_trade_sent(packet_id, packet));
    DIAGNOSTIC_IF_ENABLED(NET_LOG_VERBOSE,
                          diagnostic_protocol_override_packet(packet_id, reinterpret_cast<u32>(packet)));
    if (packet_id == PACKET_REQUEST_CHUNK_RADIUS) {
        client_chunk_radius_request(packet);
        world_join_trace_radius_sender(handler, identifier);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_radius_request(
                                                static_cast<NativeChunkRadiusPacketView *>(packet)->radius));
    }
    if (packet_id == PACKET_LOGIN) {
        char username_buf[64];
        const char *username = nullptr;
        void *login_data = static_cast<NativeLoginPacketView *>(packet)->connection_request;
        if (login_data) {
            NativeGstdString *p_str = &static_cast<LoginIdentity *>(login_data)->player_name;
            const char *raw_name = nullptr;
            u32 name_len = 0;
            if (native_string_view(p_str, &raw_name, &name_len) && raw_name && name_len > 0) {
                u32 copy_len = name_len < sizeof(username_buf) - 1 ? name_len : sizeof(username_buf) - 1;
                for (u32 i = 0; i < copy_len; i++) {
                    username_buf[i] = raw_name[i];
                }
                username_buf[copy_len] = '\0';
                username = username_buf;
            }
        }
        if (username) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_login_username(username));
        }
        zero(&payload, sizeof(payload));
        if (prepared_login_payload || !native_login_build_payload(&payload, username)) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_login_payload_rejected());
            return;
        }
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_login_payload_ready());
        prepared_login_payload = &payload;
        prepared = 1;
    }
    NetworkHandlerSendFn original = reinterpret_cast<NetworkHandlerSendFn>(network_handler_send_hook.trampoline);
    HostPackFormat previous = host_pack_peer_format();
    if (packet_id == PACKET_RESOURCE_PACKS_INFO) {
        host_pack_peer_begin(handler, identifier);
    }
    original(handler, identifier, packet);
    host_pack_peer_end(previous);
    if (prepared) {
        prepared_login_payload = nullptr;
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&payload);
    }
}

static void on_login_packet_write(void *, void *stream, void *, void *) {
    if (!prepared_login_payload) {
        return;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_login_packet_write(PROTOCOL_VERSION));
    reinterpret_cast<BinaryStreamWriteBigEndianIntFn>(SEAM_BinaryStream_writeSignedBigEndianInt)(stream,
                                                                                                 PROTOCOL_VERSION);
    reinterpret_cast<BinaryStreamWriteByteFn>(SEAM_BinaryStream_writeByte)(stream, 0u);
    reinterpret_cast<BinaryStreamWriteStringFn>(SEAM_BinaryStream_writeString)(stream, prepared_login_payload);
}

int protocol_override_install() {
    volatile u32 *protocol = reinterpret_cast<volatile u32 *>(SEAM_game_protocol_version);
    prepared_login_payload = nullptr;
    *protocol = PROTOCOL_VERSION;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_protocol_override_set_version(*protocol));

    zero(&login_packet_write_hook, sizeof(login_packet_write_hook));
    login_packet_write_hook.target = SEAM_LoginPacket_write;
    login_packet_write_hook.replacement = reinterpret_cast<u32>(on_login_packet_write);
    login_packet_write_hook.expected[0] = 0xE92D4038u;
    login_packet_write_hook.expected[1] = 0xE1A05001u;
    if (s->host.install_hook(&login_packet_write_hook)) {
        return -63;
    }

    zero(&network_handler_send_hook, sizeof(network_handler_send_hook));
    network_handler_send_hook.target = SEAM_NetworkHandler_send;
    network_handler_send_hook.replacement = reinterpret_cast<u32>(on_network_handler_send);
    network_handler_send_hook.expected[0] = 0xE92D41F0u;
    network_handler_send_hook.expected[1] = 0xE280601Cu;
    if (s->host.install_hook(&network_handler_send_hook)) {
        return -61;
    }

    return login_reader_install();
}
