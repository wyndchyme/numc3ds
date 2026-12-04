#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../runtime/thread_identity.h"
#include "native_packet_views.h"
#include "network/network_views.h"

#include "item/map_saved_data_view.h"
#include "map_packet_identity.h"
#include "../../hook_manager.h"
#include "../../seams.h"

enum {
    PACKET_SENDER_VTBL_SEND_TO_USER = 3,
};

using FullMapPacketFn = void *(*)(void *, void *, void *);
using MapUpdatePacketFn = void (*)(void **, void *, void *);
using TrackedMapPacketFn = void (*)(void **, void *, void *, void *);
using MapRequestFn = void (*)(void *, u32, u32, u32);

constinit static NuMC3DS_Hook full_packet_hook{};
constinit static NuMC3DS_Hook update_packet_hook{};
constinit static NuMC3DS_Hook tracked_packet_hook{};
constinit static NuMC3DS_Hook request_handler_hook{};
constinit static NuMC3DS_Hook request_hook{};
constinit static NuMC3DS_Hook request_write_hook{};

struct MapRequestContext {
    std::atomic<void *> thread;
    const u32 *id;
};

constinit static MapRequestContext request_contexts[16]{};

static MapRequestContext *request_context(int create) {
    void *thread = runtime_thread_identity();
    for (u32 i = 0; i < 16; i++) {
        if (request_contexts[i].thread == thread) {
            return &request_contexts[i];
        }
    }
    if (create) {
        for (u32 i = 0; i < 16; i++) {
            if (numc3ds::try_transition(request_contexts[i].thread, nullptr, thread, std::memory_order_acq_rel,
                                        std::memory_order_acquire)) {
                return &request_contexts[i];
            }
        }
    }
    return nullptr;
}

static void set_map_identity(void *packet, const void *data) {
    if (!packet || !data) {
        return;
    }
    u32 *begin = static_cast<NativeMapDataPacketView *>(packet)->ids_begin;
    u32 *end = static_cast<NativeMapDataPacketView *>(packet)->ids_end;
    /* native packet builders store player map-slot indices, the IP protocol carries the saved map's
       EntityUniqueID, native builders emit one ID */
    if (!begin || end != begin + 2) {
        return;
    }
    cp(begin, reinterpret_cast<const u8 *>((static_cast<const MapSavedDataView *>(data))->uuid), 8u);
    static_cast<NativeMapDataPacketView *>(packet)->scale = static_cast<const MapSavedDataView *>(data)->scale;
}

static void *on_full_map_packet(void *packet, void *data, void *level) {
    void *result = reinterpret_cast<FullMapPacketFn>(full_packet_hook.trampoline)(packet, data, level);
    set_map_identity(packet, data);
    return result;
}

static void on_map_update_packet(void **out, void *data, void *player) {
    reinterpret_cast<MapUpdatePacketFn>(update_packet_hook.trampoline)(out, data, player);
    if (out) {
        set_map_identity(*out, data);
    }
}

static void on_tracked_map_packet(void **out, void *tracked, void *data, void *level) {
    reinterpret_cast<TrackedMapPacketFn>(tracked_packet_hook.trampoline)(out, tracked, data, level);
    if (out) {
        set_map_identity(*out, data);
    }
}

static void on_map_request(void *level, u32 unused, u32 lo, u32 hi) {
    u32 id[2] = {lo, hi};
    MapRequestContext *context = request_context(1);
    if (!context) {
        return;
    }
    const u32 *previous = context->id;
    context->id = id;
    reinterpret_cast<MapRequestFn>(request_hook.trampoline)(level, unused, lo, hi);
    context->id = previous;
    if (!previous) {
        context->thread = nullptr;
    }
}

static void on_map_request_write(void *packet, void *stream) {
    MapRequestContext *context = request_context(0);
    if (context && context->id) {
        reinterpret_cast<void (*)(void *, const u32 *)>(SEAM_BinaryStream_writeEntityUniqueId)(stream, context->id);
        return;
    }
    reinterpret_cast<void (*)(void *, void *)>(request_write_hook.trampoline)(packet, stream);
}

static void send_map_packet(void *sender, void *identifier, void *packet) {
    reinterpret_cast<void (*)(void *, void *, void *)>(
        (*static_cast<void ***>(sender))[PACKET_SENDER_VTBL_SEND_TO_USER])(sender, identifier, packet);
}

static void on_map_request_received(void *handler, void *identifier, void *packet) {
    void *update = nullptr;
    void *level;
    level = static_cast<ServerNetworkHandlerView *>(handler)->level;
    void *sender;
    sender = static_cast<ServerNetworkHandlerView *>(handler)->sender;
    const u32 *id = static_cast<NativeMapRequestPacketView *>(packet)->id;
    if (!level || !sender ||
        !reinterpret_cast<int (*)(void *, u32, u32, u32)>(SEAM_Level_doesMapExist)(level, 0, id[0], id[1])) {
        return;
    }
    void *data = reinterpret_cast<void *(*)(void *, u32, u32, u32)>(SEAM_Level_getMapSavedData)(level, 0, id[0], id[1]);
    if (!data) {
        return;
    }
    void *full = reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(0x4cu);
    if (!full) {
        return;
    }
    on_full_map_packet(full, data, level);
    send_map_packet(sender, identifier, full);
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(full))[NATIVE_VTBL_DELETE])(full);
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Level_getPrimaryLocalPlayer)(level);
    if (!player) {
        return;
    }
    on_map_update_packet(&update, data, player);
    if (update) {
        send_map_packet(sender, identifier, update);
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(update))[NATIVE_VTBL_DELETE])(update);
    }
}

int map_packet_identity_install() {
    zero(request_contexts, sizeof(request_contexts));
    if (hook_install_pair(&full_packet_hook, SEAM_ClientNetworkHandler_handleFullChunkMapPacket, on_full_map_packet,
                          0xE92D4FF7u, 0xE24DD050u)) {
        return -181;
    }
    if (hook_install_pair(&update_packet_hook, SEAM_ClientNetworkHandler_handleMapItemDataPacketImpl,
                          on_map_update_packet, 0xE92D4FF0u, 0xE1A06001u)) {
        return -182;
    }
    if (hook_install_pair(&tracked_packet_hook, SEAM_ClientNetworkHandler_handleMapInfoRequestPacket,
                          on_tracked_map_packet, 0xE92D4FF0u, 0xE1A05001u)) {
        return -183;
    }
    if (hook_install_pair(&request_handler_hook, SEAM_ServerNetworkHandler_handleMapInfoRequestPacket,
                          on_map_request_received, 0xE92D47F0u, 0xE1A05000u)) {
        return -184;
    }
    if (hook_install_pair(&request_hook, SEAM_Level_handleMapInfoRequest, on_map_request, 0xE92D401Fu, 0xE24DD028u)) {
        return -185;
    }
    return hook_install_pair(&request_write_hook, SEAM_MapInfoRequestPacket_write, on_map_request_write, 0xE1A02001u,
                             0xE2801008u);
}
