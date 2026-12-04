#include "../protocol/native_packet_views.h"
#include "game_views.h"
#include "host_pause.h"

#include "server_chunk_sender.h"
#include "../peers/peer_capabilities.h"
#include "../session/ip_host_service.h"
#include "../session/transport_selector.h"
#include "../protocol/protocol.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../util/string_util.h"

enum {
    PLAYER_VTBL_SEND_INVENTORY_PACKET = 345,
    PLAYER_VTBL_SEND_INVENTORY_CONTENTS = 0x400 / 4,
    PLAYER_VTBL_DIMENSION = 0x1F8 / 4,
    PACKET_VTBL_ID = 2,
};

enum { ENTITY_FLAGS_BYTES = 24, ENTITY_FLAG_IMMOBILE = 16 };

enum {
    TITLE_CLEAR = 0,
    TITLE_TITLE = 2,
    TITLE_TIMES = 5,
    /* Ticks, the title is cleared on resume, so it only has to outlast the pause */
    TITLE_STAY = 20 * 60 * 30,
    TITLE_FADE_OUT = 10,
};

enum { MAX_DROPPED_PEERS = 8, RESYNC_CHUNK_RADIUS = 1 };

constinit static NuMC3DS_Hook pause_hook{}, dispatch_hook{};
constinit static int paused{};
constinit static void *dropped_peers[MAX_DROPPED_PEERS]{};

static void *player_peer(void *player) {
    return (reinterpret_cast<void *(*)(void *, const void *)>(SEAM_NetworkHandler_getEncryptedPeerForUser))(
        static_cast<ServerPlayerView *>(player)->network_handler,
        static_cast<PlayerView *>(player)->network_identifier);
}

static void send_packet(void *player, void *packet) {
    reinterpret_cast<void (*)(void *, void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_SEND_INVENTORY_PACKET])(
        player, packet);
}

static void send_movement_lock(void *player, int locked) {
    const void *flags = reinterpret_cast<void *(*)(void *, u32)>(SEAM_SynchedEntityData_find)(
        static_cast<EntityView *>(player)->synched_data, 0);
    if (!flags) {
        return;
    }

    void *packet = nullptr;
    reinterpret_cast<void (*)(void **, u32)>(SEAM_MinecraftPackets_createPacket)(&packet, PACKET_SET_ENTITY_DATA);
    if (!packet) {
        return;
    }

    /* send a temporary client-lock copy to preserve saved entity data */
    u64 entry[ENTITY_FLAGS_BYTES / sizeof(u64)];
    cp(entry, flags, sizeof(entry));
    if (locked) {
        entry[2] |= static_cast<u64>(1) << ENTITY_FLAG_IMMOBILE;
    }
    NativeSetEntityDataPacketView *fields = static_cast<NativeSetEntityDataPacketView *>(packet);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_Entity_getRuntimeID)(fields->runtime_id, player);
    void *item = entry;
    void **items = &item;
    fields->items_begin = items;
    fields->items_end = items + 1;
    fields->items_capacity = items + 1;
    send_packet(player, packet);
    /* the packet borrowed stack storage for synchronous serialization */
    fields->items_begin = fields->items_end = fields->items_capacity = nullptr;
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(packet))[NATIVE_VTBL_DELETE])(packet);
}

static void send_title(void *player, int type, const char *text) {
    void *packet = nullptr;
    reinterpret_cast<void (*)(void **, u32)>(SEAM_MinecraftPackets_createPacket)(&packet, PACKET_SET_TITLE);
    if (!packet) {
        return;
    }
    NativeTitlePacketView *fields = static_cast<NativeTitlePacketView *>(packet);
    fields->type = type;
    fields->fade_in = 0;
    fields->stay = TITLE_STAY;
    fields->fade_out = TITLE_FADE_OUT;
    if (text) {
        u32 value = 0;
        make_str(&value, text);
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&fields->text, &value);
        drop_str(&value);
    }
    send_packet(player, packet);
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(packet))[NATIVE_VTBL_DELETE])(packet);
}

static int take_dropped(void *peer) {
    for (u32 index = 0; index < MAX_DROPPED_PEERS; index++) {
        if (dropped_peers[index] == peer) {
            dropped_peers[index] = nullptr;
            return 1;
        }
    }
    return 0;
}

static void remember_dropped(void *peer) {
    void **free_slot = nullptr;
    for (u32 index = 0; index < MAX_DROPPED_PEERS; index++) {
        if (dropped_peers[index] == peer) {
            return;
        }
        if (!dropped_peers[index] && !free_slot) {
            free_slot = &dropped_peers[index];
        }
    }
    if (free_slot) {
        *free_slot = peer;
    }
}

/* send back what the guest's client may have changed while its packets were dropped:
   its inventory, and the chunks it could reach without moving */
static void resync(void *player) {
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_SEND_INVENTORY_CONTENTS])(player);
    const float *position = static_cast<const EntityView *>(player)->position;
    int x = static_cast<int>(position[0]), z = static_cast<int>(position[2]);
    x = (static_cast<float>(x) > position[0] ? x - 1 : x) >> 4;
    z = (static_cast<float>(z) > position[2] ? z - 1 : z) >> 4;
    int queued[3] = {reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[PLAYER_VTBL_DIMENSION])(player),
                     0, 0};
    for (int dz = -RESYNC_CHUNK_RADIUS; dz <= RESYNC_CHUNK_RADIUS; dz++) {
        for (int dx = -RESYNC_CHUNK_RADIUS; dx <= RESYNC_CHUNK_RADIUS; dx++) {
            queued[1] = x + dx;
            queued[2] = z + dz;
            (void)server_chunk_sender_send(player, queued);
        }
    }
}

static int on_notify(void *capture, void *player) {
    if (transport_selector_kind() == TRANSPORT_IP) {
        const u8 *context = *static_cast<const u8 **>(capture);
        int locked = context[4] != 0;
        if (!ip_host_service_is_host()) {
            paused = 0;
            return (reinterpret_cast<int (*)(void *, void *)>(pause_hook.trampoline))(capture, player);
        }
        paused = locked;
        /* loading also notifies LocalPlayer on the hosting console, the network
           field at +0x19A0 exists only in ServerPlayer */
        if (*static_cast<const u32 *>(player) != SEAM_ServerPlayer_vtable) {
            return (reinterpret_cast<int (*)(void *, void *)>(pause_hook.trampoline))(capture, player);
        }
        send_movement_lock(player, locked);
        void *peer = player_peer(player);
        /* NuMC3DS guests show the native pause screen from the pause event */
        if (peer && !peer_capabilities_has(peer, PEER_CAPABILITY_HOST_PAUSE)) {
            if (locked) {
                send_title(player, TITLE_TIMES, nullptr);
                send_title(player, TITLE_TITLE, "Waiting for the host...");
            } else {
                send_title(player, TITLE_CLEAR, nullptr);
            }
        }
        if (peer && !locked && take_dropped(peer)) {
            resync(player);
        }
    }
    return (reinterpret_cast<int (*)(void *, void *)>(pause_hook.trampoline))(capture, player);
}

/* local players never pass through dispatch */
[[gnu::used, gnu::noinline]] static int accepts_packet(void *packet, const void *sender,
                                                       void *network_handler) asm("accepts_packet");
[[gnu::used, gnu::noinline]] static int accepts_packet(void *packet, const void *sender, void *network_handler) {
    if (!paused || !ip_host_service_is_host()) {
        return 1;
    }
    switch (reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(packet))[PACKET_VTBL_ID])(packet)) {
        case PACKET_LOGIN:
        case PACKET_CLIENT_TO_SERVER_HANDSHAKE:
        case PACKET_DISCONNECT:
        case PACKET_RESOURCE_PACK_CLIENT_RESPONSE:
        case PACKET_REQUEST_CHUNK_RADIUS:
        case PACKET_RESOURCE_PACK_CHUNK_REQUEST:
            return 1;
        default:
            break;
    }
    void *peer = reinterpret_cast<void *(*)(void *, const void *)>(SEAM_NetworkHandler_getEncryptedPeerForUser)(
        network_handler, sender);
    if (peer) {
        remember_dropped(peer);
    }
    return 0;
}

/* replaces the packet handle call, entry r0 is the packet, r1 its vtable, r2 the
   callback, r4 the sender and r7 the NetworkHandler, Handled or dropped, resume
   after the call with r4-r11 and SP intact */
[[gnu::naked]] static void on_dispatch_handle() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r1, r4\n"
        "mov r2, r7\n"
        "bl accepts_packet\n"
        "cmp r0, #0\n"
        "pop {r0-r3, r12, lr}\n"
        "beq 1f\n"
        "ldr r3, [r1, #0x18]\n"
        "mov r1, r4\n"
        "blx r3\n"
        "1:\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_NetworkHandler_dispatchIncoming_handleResume) "\n");
}

int host_pause_install() {
    int result =
        hook_install_pair(&pause_hook, SEAM_ProgressScreen_notifyPlayerPause, on_notify, 0xE92D4010u, 0xE5900000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&dispatch_hook, SEAM_NetworkHandler_dispatchIncoming_handleHook, on_dispatch_handle,
                             0xE5913018u, 0xE1A01004u);
}
