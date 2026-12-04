#include "network/protocol/native_packet_views.h"
#include "network/network_views.h"
#include "game_views.h"
#include "server_network_handler.h"
#include "../../internal.h"
#include "../player_limits.h"
#include "../session/ip_host_service.h"

enum {
    PACKET_SENDER_SEND_BYTE_OFFSET = 0xC,
};

void *server_network_handler_for_game(void *game) {
    if (!game) {
        return nullptr;
    }
    void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
    if (!client) {
        return nullptr;
    }
    void *minecraft = static_cast<ClientInstanceView *>(client)->storage_owner;
    if (!minecraft) {
        return nullptr;
    }
    void *session;
    session = static_cast<MinecraftSessionOwnerView *>(minecraft)->session;
    return session ? static_cast<MinecraftSessionView *>(session)->server_handler : nullptr;
}

void *server_network_handler_resolve_player(void *game, void *entity) {
    if (!entity) {
        return nullptr;
    }
    void *handler = server_network_handler_for_game(game);
    if (!handler) {
        return entity;
    }
    void *players = static_cast<ServerNetworkHandlerView *>(handler)->level;
    if (!players) {
        return entity;
    }
    void **current = static_cast<LevelView *>(players)->server_players_begin;
    void **end = static_cast<LevelView *>(players)->server_players_end;
    const u32 *entity_id = reinterpret_cast<const u32 *(*)(void *)>(SEAM_Entity_getUniqueID)(entity);
    if (!entity_id) {
        return entity;
    }
    for (; current && current != end; current++) {
        if (*current) {
            const u32 *candidate_id = reinterpret_cast<const u32 *(*)(void *)>(SEAM_Entity_getUniqueID)(*current);
            if (candidate_id && candidate_id[0] == entity_id[0] && candidate_id[1] == entity_id[1]) {
                return *current;
            }
        }
    }
    return entity;
}

static int active_player_count(void *handler) {
    int count = 0;
    if (!handler) {
        return 0;
    }
    void *level;
    level = static_cast<ServerNetworkHandlerView *>(handler)->level;
    if (!level) {
        return 0;
    }
    void **current = static_cast<LevelView *>(level)->server_players_begin;
    void **end = static_cast<LevelView *>(level)->server_players_end;
    while (current != end) {
        if (*current && !reinterpret_cast<int (*)(void *)>(SEAM_Entity_isRemoved)(*current)) {
            count++;
        }
        current++;
    }
    return count;
}

int server_network_handler_max_players(void *handler) {
    return handler ? static_cast<ServerNetworkHandlerView *>(handler)->maximum_players : 0;
}

int server_network_handler_set_max_players(void *handler, int requested, int *applied) {
    int result = 0;
    if (!handler) {
        return SERVER_PLAYER_LIMIT_FAILED;
    }
    int active = active_player_count(handler);
    if (active < 1) {
        active = 1;
    }
    int value = requested;
    if (value > NETWORK_MAX_PLAYERS) {
        value = NETWORK_MAX_PLAYERS;
        result = 1;
    }
    if (value < active) {
        value = active;
        result = -1;
    }
    if (!ip_host_service_set_player_limit(static_cast<u32>(value))) {
        return SERVER_PLAYER_LIMIT_FAILED;
    }
    int previous = server_network_handler_max_players(handler);
    static_cast<ServerNetworkHandlerView *>(handler)->maximum_players = value;
    if (previous != value) {
        reinterpret_cast<void (*)(void *)>(SEAM_ServerNetworkHandler_updateServerAnnouncement)(handler);
    }
    if (applied) {
        *applied = value;
    }
    return result;
}

int server_network_handler_on_transfer_request(void *handler, const void *identifier, const char *address, int port) {
    void *packet = nullptr;
    u32 string = 0;
    u32 scratch = 0;
    if (!handler || !identifier || !address) {
        return 0;
    }
    void *sender;
    sender = static_cast<ServerNetworkHandlerView *>(handler)->sender;
    if (!sender) {
        return 0;
    }
    reinterpret_cast<void (*)(void **, u32)>(SEAM_MinecraftPackets_createPacket)(&packet, 0x56);
    if (!packet) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&string, address, &scratch);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(
        reinterpret_cast<u8 *>(&static_cast<NativeTransferPacketView *>(packet)->address), &string);
    static_cast<NativeTransferPacketView *>(packet)->port = port;
    (*reinterpret_cast<void (**)(void *, const void *, const void *)>(
        *static_cast<u32 *>(sender) + PACKET_SENDER_SEND_BYTE_OFFSET))(sender, identifier, packet);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&string);
    reinterpret_cast<PacketDtor>(SEAM_TransferPacket_dtor)(packet);
    return 1;
}
