#include <atomic>
#include "network/network_views.h"
#include "sd_logger.h"
#include "world_join_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/state.h"
#include "../core/network/protocol/native_packet_views.h"

enum {
    CONNECTION_DISCONNECTED = 0x40,
    PACKET_FULL_CHUNK = 0x3A,
    PACKET_CHUNK_RADIUS_REPLY = 0x46,
    PACKET_PLAYER_LIST = 0x3F,
};

enum {
    CONNECTION_IDENTIFIER = 0x18,
    CONNECTION_PEER = 0x34,
};

using PacketHandlerFn = void (*)(void *, void *, void *);

constinit static NuMC3DS_Hook play_status_hook{};
constinit static NuMC3DS_Hook radius_hook{};
constinit static u32 packet_counts[256]{};
constinit static u32 chunks_handled{};
constinit static u32 section_reports{};
constinit static u32 last_packet_id{};
constinit static u32 last_report{};
constinit static int last_play_status{};
constinit static int tracing{};
constinit static u32 updates{};
constinit static u32 uploads{};
/* PlayStatusPacket */
struct PlayStatusPacketView {
    u8 reserved00[0x8];
    int status;
};

static_assert(offsetof(PlayStatusPacketView, status) == 0x8, "PlayStatusPacketView.status");

constinit static std::atomic<u32> datagrams_sent{};
constinit static std::atomic<u32> datagrams_received{};
constinit static std::atomic<u32> send_errors{};
constinit static u32 connection_count{};
constinit static void *network_callback{};

void world_join_trace_begin() {
    if (!sd_logger_enabled()) {
        return;
    }
    zero(packet_counts, sizeof(packet_counts));
    chunks_handled = 0;
    section_reports = 0;
    last_packet_id = 0;
    last_report = 0;
    last_play_status = -1;
    tracing = 1;
    updates = 0;
    uploads = 0;
    datagrams_sent = 0;
    datagrams_received = 0;
    send_errors = 0;
    connection_count = 0;
    network_callback = nullptr;
}

void world_join_trace_update(void *handler) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!tracing || !handler) {
        return;
    }
    updates += 1;
    /* NetworkHandler_update iterates 0x48-byte Connection records and
       dispatches through the callback at +0x2c */
    const u8 *begin = static_cast<NetworkHandlerView *>(handler)->connections_begin;
    const u8 *end = static_cast<NetworkHandlerView *>(handler)->connections_end;
    connection_count = begin && end >= begin ? static_cast<u32>(end - begin) / 0x48u : 0;
    network_callback = static_cast<NetworkHandlerView *>(handler)->observer;
}

void world_join_trace_upload() {
    if (!sd_logger_enabled()) {
        return;
    }
    if (sd_logger_enabled() && tracing) {
        uploads += 1;
    }
}

void world_join_trace_datagram_sent(int result) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!tracing) {
        return;
    }
    if (result == 0) {
        datagrams_sent += 1;
    } else {
        send_errors += 1;
    }
}

void world_join_trace_datagram_received() {
    if (!sd_logger_enabled()) {
        return;
    }
    if (sd_logger_enabled() && tracing) {
        datagrams_received += 1;
    }
}

void world_join_trace_radius_sender(void *handler, void *identifier) {
    if (!sd_logger_enabled()) {
        return;
    }
    void *peer = nullptr;
    if (!tracing || !handler || !identifier) {
        return;
    }
    u8 *connection = static_cast<NetworkHandlerView *>(handler)->connections_begin;
    u8 *end = static_cast<NetworkHandlerView *>(handler)->connections_end;
    /* match the same identifier and closing flag as NetworkHandler_send */
    while (connection && connection < end) {
        if (!connection[CONNECTION_DISCONNECTED] &&
            *reinterpret_cast<u32 *>(static_cast<u8 *>(identifier) + CONNECTION_IDENTIFIER) ==
                *reinterpret_cast<u32 *>(connection + CONNECTION_IDENTIFIER) &&
            reinterpret_cast<int (*)(void *, void *)>(SEAM_NetworkIdentifier_equalsTypeData)(identifier, connection)) {
            peer = *reinterpret_cast<void **>(connection + CONNECTION_PEER);
            break;
        }
        connection += 0x48;
    }
    if (net_log_open(NET_LOG_INFO, "world_join", "radius_peer")) {
        net_log_hex("handler", reinterpret_cast<u32>(handler));
        net_log_hex("peer", reinterpret_cast<u32>(peer));
        net_log_close();
    }
}

void world_join_trace_receive(u32 packet_id) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!tracing) {
        return;
    }
    last_packet_id = packet_id;
    if (packet_id >= sizeof(packet_counts) / sizeof(packet_counts[0])) {
        return;
    }
    packet_counts[packet_id] += 1;
    if (packet_counts[packet_id] <= 2) {
        if (net_log_open(NET_LOG_INFO, "world_join", "receive")) {
            net_log_dec("id", packet_id);
            net_log_dec("count", packet_counts[packet_id]);
            net_log_close();
        }
    }
}

void world_join_trace_progress(int status) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!tracing) {
        return;
    }
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (status != 0x10 && status != 0x20 && now - last_report < 2000u) {
        return;
    }
    last_report = now;
    if (net_log_open(NET_LOG_INFO, "world_join", "waiting")) {
        net_log_signed("progress", status);
        net_log_signed("play_status", last_play_status);
        net_log_dec("last_id", last_packet_id);
        net_log_dec("chunks_received", packet_counts[PACKET_FULL_CHUNK]);
        net_log_dec("chunks_handled", chunks_handled);
        net_log_dec("radius_replies", packet_counts[PACKET_CHUNK_RADIUS_REPLY]);
        net_log_dec("player_lists", packet_counts[PACKET_PLAYER_LIST]);
        net_log_close();
    }
    if (net_log_open(NET_LOG_INFO, "world_join", "network_activity")) {
        net_log_dec("updates", updates);
        net_log_dec("uploads", uploads);
        net_log_dec("udp_sent", datagrams_sent);
        net_log_dec("udp_received", datagrams_received);
        net_log_dec("send_errors", send_errors);
        net_log_dec("connections", connection_count);
        net_log_hex("callback", reinterpret_cast<u32>(network_callback));
        net_log_close();
    }
    if (status == 0x10 || status == 0x20) {
        tracing = 0;
    }
}

static void on_play_status(void *handler, void *identifier, void *packet) {
    if (sd_logger_enabled() && tracing) {
        last_play_status = static_cast<const PlayStatusPacketView *>(packet)->status;
        if (net_log_open(NET_LOG_INFO, "world_join", "play_status")) {
            net_log_signed("value", last_play_status);
            net_log_close();
        }
    }
    reinterpret_cast<PacketHandlerFn>(play_status_hook.trampoline)(handler, identifier, packet);
}

static void on_radius_updated(void *handler, void *identifier, void *packet) {
    if (sd_logger_enabled() && tracing) {
        if (net_log_open(NET_LOG_INFO, "world_join", "radius_updated")) {
            net_log_dec("radius", static_cast<u32>((static_cast<const NativeChunkRadiusPacketView *>(packet))->radius));
            net_log_close();
        }
    }
    reinterpret_cast<PacketHandlerFn>(radius_hook.trampoline)(handler, identifier, packet);
}

void world_join_trace_chunk_sections(u32 wire, u32 retained) {
    if (sd_logger_enabled() && section_reports < 4 && net_log_open(NET_LOG_INFO, "world_join", "chunk_sections")) {
        net_log_dec("wire", wire);
        net_log_dec("retained", retained);
        net_log_close();
        section_reports++;
    }
}

int world_join_trace_chunk_begin(const void *packet) {
    if (!sd_logger_enabled()) {
        return 0;
    }
    int log_chunk = tracing && chunks_handled < 4;
    if (log_chunk) {
        if (net_log_open(NET_LOG_INFO, "world_join", "chunk_begin")) {
            net_log_signed("x", static_cast<const NativeFullChunkPacketView *>(packet)->position[0]);
            net_log_signed("z", static_cast<const NativeFullChunkPacketView *>(packet)->position[1]);
            net_log_close();
        }
    }
    return log_chunk;
}

void world_join_trace_chunk_end(int log_chunk) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (sd_logger_enabled() && tracing) {
        chunks_handled += 1;
    }
    if (log_chunk) {
        if (net_log_open(NET_LOG_INFO, "world_join", "chunk_end")) {
            net_log_dec("count", chunks_handled);
            net_log_close();
        }
    }
}

static int install_handler(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first_instruction,
                           u32 second_instruction) {
    zero(hook, sizeof(*hook));
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first_instruction;
    hook->expected[1] = second_instruction;
    return s->host.install_hook(hook);
}

int world_join_trace_install() {
    /* the wrappers keep native packet handling */
    int result = install_handler(&play_status_hook, SEAM_ClientNetworkHandler_handlePlayStatusPacket,
                                 reinterpret_cast<u32>(on_play_status), 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&radius_hook, SEAM_ClientNetworkHandler_handleChunkRadiusUpdatedPacket,
                                     on_radius_updated, 0xE92D4010u, 0xE5921008u);
    if (result) {
        return result;
    }
    return 0;
}
