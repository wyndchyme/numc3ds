#include "../../util/secure_zero.h"
#include "../../util/string_util.h"
#include "invite_transport.h"

enum { ALLOCATION_GRACE_MS = 60000 };

constinit static u32 next_peer_token{};

static void configure_alternate_port(TurnClient &turn, const InviteTurnCredentials &credentials) {
    if (turn.server.port == 3478 && streq(credentials.host, "turn.cloudflare.com")) {
        turn.alternate_port = 53;
    }
}

static void swap_bytes(void *left, void *right, u32 length) {
    u8 *a = static_cast<u8 *>(left);
    u8 *b = static_cast<u8 *>(right);
    for (u32 index = 0; index < length; index++) {
        u8 temporary = a[index];
        a[index] = b[index];
        b[index] = temporary;
    }
}

struct RouteSender {
    InviteTransport *transport;
    DatagramBackend *backend;
    TurnClient *turn;
};

static int emit(void *context, const DatagramEndpoint *destination, int via_relay, const void *packet, u32 length) {
    const auto *sender = static_cast<const RouteSender *>(context);
    InviteTransport *transport = sender->transport;
    if (via_relay) {
        return turn_client_send(sender->turn, sender->backend, destination, packet, length, transport->relay,
                                sizeof(transport->relay), transport->now_ms);
    }
    return datagram_backend_send(sender->backend, destination, packet, length);
}

static void update_permissions(InviteTransport *transport, bool previous, u32 now_ms) {
    DatagramEndpoint peers[static_cast<int>(INVITE_MAX_PEERS) * static_cast<int>(PEER_ROUTE_PATHS)];
    u32 count = 0;
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        const InviteTransportPeer *peer = &transport->peers[index];
        if (!peer->present) {
            continue;
        }
        const PeerRoutePaths &paths = previous ? peer->route.previous : peer->route.current;
        for (u32 path = 0; path < paths.count; path++) {
            if (paths.entries[path].via_relay) {
                peers[count++] = paths.entries[path].endpoint;
            }
        }
    }
    TurnClient *turn = previous ? &transport->alternate_turn : &transport->turn;
    turn_client_set_peers(turn, peers, count, now_ms);
}

int invite_transport_init(InviteTransport *transport, DatagramBackend *backend, u8 role,
                          const DatagramEndpoint *turn_server, const InviteTurnCredentials *credentials,
                          const u8 seed[PEER_RANDOM_SEED_BYTES], u32 now_ms) {
    if (!transport || !backend || backend->state != DATAGRAM_STARTED || !credentials ||
        (role != PEER_PACKET_HOST && role != PEER_PACKET_GUEST)) {
        return 0;
    }
    zero(transport, sizeof(*transport));
    if (!peer_random_init(&transport->random, seed) ||
        !turn_client_init(&transport->turn, turn_server, credentials->username, credentials->password, peer_random_fill,
                          &transport->random, now_ms)) {
        invite_transport_close(transport);
        return 0;
    }
    configure_alternate_port(transport->turn, *credentials);
    transport->backend = backend;
    transport->role = role;
    transport->now_ms = now_ms;
    return 1;
}

int invite_transport_set_peers(InviteTransport *transport, const InvitePeerDescription *peers, u32 count, u32 now_ms) {
    if (!transport || !transport->backend || count > INVITE_MAX_PEERS || (count && !peers) ||
        (transport->role == PEER_PACKET_GUEST && count > 1)) {
        return 0;
    }
    u32 retained = 0;
    /* Validate the complete snapshot before replacing any live route */
    for (u32 index = 0; index < count; index++) {
        const InvitePeerDescription *peer = &peers[index];
        if (!peer->slot || peer->slot > INVITE_MAX_PEERS || peer->candidate_count > INVITE_MAX_CANDIDATES ||
            (retained & (1u << (peer->slot - 1)))) {
            return 0;
        }
        PeerRoutePaths scratch{};
        if (!peer_route_candidates(scratch, peer->candidates, peer->candidate_count, now_ms)) {
            return 0;
        }
        retained |= 1u << (peer->slot - 1);
    }
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        InviteTransportPeer *peer = &transport->peers[index];
        if (peer->present && !(retained & (1u << index))) {
            peer_route_clear(&peer->route);
            zero(peer, sizeof(*peer));
        }
    }
    for (u32 index = 0; index < count; index++) {
        const InvitePeerDescription *description = &peers[index];
        InviteTransportPeer *peer = &transport->peers[description->slot - 1];
        if (!peer->present || !secure_equal(peer->identity.id, description->id, sizeof(description->id)) ||
            !secure_equal(peer->identity.packet_key, description->packet_key, sizeof(description->packet_key))) {
            if (next_peer_token == 0xffffffffu) {
                return 0;
            }
            peer_route_clear(&peer->route);
            if (!peer_route_init(&peer->route, description->packet_key, transport->role, description->slot,
                                 peer_random_fill, &transport->random, now_ms)) {
                return 0;
            }
            peer->token = ++next_peer_token;
        }
        peer_route_candidates(peer->route.current, description->candidates, description->candidate_count, now_ms);
        if (transport->alternate_state == ALTERNATE_RETIRING) {
            peer_route_candidates(peer->route.previous, description->candidates, description->candidate_count, now_ms);
        }
        peer->identity = *description;
        peer->present = 1;
    }
    update_permissions(transport, false, now_ms);
    if (transport->alternate_state == ALTERNATE_RETIRING) {
        update_permissions(transport, true, now_ms);
    }
    return 1;
}

int invite_transport_renew(InviteTransport *transport, DatagramBackend *backend, const DatagramEndpoint *server,
                           const InviteTurnCredentials *credentials, u32 now_ms) {
    if (!transport || !transport->backend || !backend || backend == transport->backend ||
        backend->state != DATAGRAM_STARTED || transport->alternate_state != ALTERNATE_IDLE || !credentials ||
        !turn_client_init(&transport->alternate_turn, server, credentials->username, credentials->password,
                          peer_random_fill, &transport->random, now_ms)) {
        return 0;
    }
    configure_alternate_port(transport->alternate_turn, *credentials);
    transport->alternate_backend = backend;
    transport->alternate_state = ALTERNATE_ALLOCATING;
    transport->alternate_deadline = now_ms + 30000;
    return 1;
}

static void close_alternate(InviteTransport *transport) {
    turn_client_close(&transport->alternate_turn, transport->alternate_backend);
    datagram_backend_stop(transport->alternate_backend);
    transport->alternate_backend = nullptr;
    transport->alternate_state = ALTERNATE_IDLE;
    for (auto &peer : transport->peers) {
        peer.route.previous.count = 0;
    }
}

static void swap_allocations(InviteTransport *transport) {
    swap_bytes(&transport->turn, &transport->alternate_turn, sizeof(TurnClient));
    DatagramBackend *previous = transport->backend;
    transport->backend = transport->alternate_backend;
    transport->alternate_backend = previous;
}

static bool previous_routes_in_use(const InviteTransport *transport, u32 now_ms) {
    for (const auto &peer : transport->peers) {
        if (peer.present && !peer_route_ready(peer.route.current, now_ms, nullptr) &&
            peer_route_ready(peer.route.previous, now_ms, nullptr)) {
            return true;
        }
    }
    return false;
}

static void update_alternate(InviteTransport *transport, u32 now_ms) {
    if (transport->alternate_state == ALTERNATE_ALLOCATING) {
        turn_client_tick(&transport->alternate_turn, transport->alternate_backend, now_ms);
        if (transport->alternate_turn.state == TURN_ACTIVE) {
            swap_allocations(transport);
            transport->alternate_state = ALTERNATE_RETIRING;
            transport->alternate_deadline = now_ms + ALLOCATION_GRACE_MS;
            for (auto &peer : transport->peers) {
                peer.route.previous = peer.route.current;
                peer.route.current.count = 0;
                peer_route_candidates(peer.route.current, peer.identity.candidates, peer.identity.candidate_count,
                                      now_ms);
            }
            // keep advertised addresses for the old socket while the new relay is being confirmed
            if (transport->candidate_count < INVITE_MAX_CANDIDATES) {
                transport->candidates[transport->candidate_count++] =
                    InviteCandidate{INVITE_CANDIDATE_RELAY, transport->turn.relayed};
            }
            update_permissions(transport, false, now_ms);
        } else if (transport->alternate_turn.state == TURN_FAILED ||
                   static_cast<s32>(now_ms - transport->alternate_deadline) >= 0) {
            close_alternate(transport);
        }
    } else if (transport->alternate_state == ALTERNATE_RETIRING) {
        if (transport->turn.state == TURN_FAILED && transport->alternate_turn.state == TURN_ACTIVE) {
            swap_allocations(transport);
            for (auto &peer : transport->peers) {
                peer.route.current = peer.route.previous;
            }
            close_alternate(transport);
        } else if (static_cast<s32>(now_ms - transport->alternate_deadline) >= 0 &&
            !previous_routes_in_use(transport, now_ms)) {
            close_alternate(transport);
            transport->generation++;
        } else {
            turn_client_tick(&transport->alternate_turn, transport->alternate_backend, now_ms);
        }
    }
}

void invite_transport_tick(InviteTransport *transport, u32 now_ms) {
    if (!transport || !transport->backend) {
        return;
    }
    transport->now_ms = now_ms;
    update_alternate(transport, now_ms);
    turn_client_tick(&transport->turn, transport->backend, now_ms);
    RouteSender current{transport, transport->backend, &transport->turn};
    RouteSender previous{transport, transport->alternate_backend, &transport->alternate_turn};
    for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
        InviteTransportPeer *peer = &transport->peers[index];
        if (peer->present) {
            peer_route_tick(&peer->route, peer->route.current, emit, &current, now_ms, transport->reply,
                            sizeof(transport->reply));
            if (transport->alternate_state == ALTERNATE_RETIRING) {
                peer_route_tick(&peer->route, peer->route.previous, emit, &previous, now_ms, transport->reply,
                                sizeof(transport->reply));
            }
        }
    }
    if (transport->turn.state == TURN_ACTIVE && transport->alternate_state != ALTERNATE_RETIRING) {
        transport->candidate_count = 2;
        transport->candidates[0] = (InviteCandidate){INVITE_CANDIDATE_MAPPED, transport->turn.mapped};
        transport->candidates[1] = (InviteCandidate){INVITE_CANDIDATE_RELAY, transport->turn.relayed};
    }
}

int invite_transport_failed(const InviteTransport *transport) {
    return transport && transport->backend && transport->turn.state == TURN_FAILED &&
           transport->alternate_state == ALTERNATE_IDLE;
}

static int known_path(const PeerRoutePaths &paths, const DatagramEndpoint *source, int via_relay) {
    for (u32 index = 0; index < paths.count; index++) {
        const PeerRoutePath *path = &paths.entries[index];
        if (path->via_relay == via_relay && datagram_endpoint_equal(&path->endpoint, source)) {
            return 1;
        }
    }
    return 0;
}

static int receive_backend(InviteTransport *transport, DatagramBackend *backend, TurnClient *turn, bool previous,
                           u8 *slot, void *payload, u32 capacity, u32 *length, u32 now_ms) {
    if (length) {
        *length = 0;
    }
    if (!transport || !transport->backend || !slot || !payload || !length) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    DatagramEndpoint source;
    transport->now_ms = now_ms;
    u32 received;
    int result = datagram_backend_receive(backend, &source, transport->wire, sizeof(transport->wire), &received);
    if (result != DATAGRAM_OK) {
        return result;
    }
    const u8 *bytes = transport->wire;
    const u8 *relayed = nullptr;
    u32 relayed_length = 0;
    int via_relay = turn_client_receive(turn, &source, bytes, received, now_ms, &source, &relayed, &relayed_length);
    if (via_relay) {
        bytes = relayed;
        received = relayed_length;
    }
    if (received < PEER_PACKET_HEADER_BYTES + PEER_PACKET_TAG_BYTES || !bytes || bytes[7] < 1 ||
        bytes[7] > INVITE_MAX_PEERS) {
        return DATAGRAM_OK;
    }
    InviteTransportPeer *peer = &transport->peers[bytes[7] - 1];
    if (!peer->present) {
        return DATAGRAM_OK;
    }
    if (previous && transport->alternate_state != ALTERNATE_RETIRING) {
        return DATAGRAM_OK;
    }
    PeerRoutePaths &paths = previous ? peer->route.previous : peer->route.current;
    RouteSender sender{transport, backend, turn};
    int known = known_path(paths, &source, via_relay);
    u64 previous_sequence = peer->route.auth.received;
    u64 previous_window = peer->route.auth.replay_window;
    if (peer_route_receive(&peer->route, paths, emit, &sender, &source, via_relay, bytes, received, now_ms, payload,
                           capacity, length, transport->reply, sizeof(transport->reply))) {
        *slot = peer->identity.slot;
    }
    if (!known &&
        (peer->route.auth.received != previous_sequence || peer->route.auth.replay_window != previous_window)) {
        update_permissions(transport, previous, now_ms);
    }
    return DATAGRAM_OK;
}

int invite_transport_receive(InviteTransport *transport, u8 *slot, void *payload, u32 capacity, u32 *length,
                             u32 now_ms) {
    if (!transport || !transport->backend) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (transport->alternate_backend) {
        if (transport->receive_cursor++ & 1) {
            int active = receive_backend(transport, transport->backend, &transport->turn, 0, slot, payload, capacity,
                                         length, now_ms);
            if (active != DATAGRAM_WOULD_BLOCK) {
                return active;
            }
        }
        int alternate = receive_backend(transport, transport->alternate_backend, &transport->alternate_turn, true, slot,
                                        payload, capacity, length, now_ms);
        if (alternate == DATAGRAM_OK) {
            return alternate;
        } else if (alternate < 0) {
            if (transport->alternate_state == ALTERNATE_RETIRING) {
                transport->generation++;
            }
            close_alternate(transport);
        }
    }
    return receive_backend(transport, transport->backend, &transport->turn, 0, slot, payload, capacity, length, now_ms);
}

int invite_transport_send(InviteTransport *transport, u8 slot, const void *payload, u32 length, u32 now_ms) {
    if (!transport || !transport->backend || !slot || slot > INVITE_MAX_PEERS) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    InviteTransportPeer *peer = &transport->peers[slot - 1];
    transport->now_ms = now_ms;
    if (!peer->present) {
        return DATAGRAM_DISCONNECTED;
    }
    RouteSender current{transport, transport->backend, &transport->turn};
    int result = peer_route_send(&peer->route, peer->route.current, emit, &current, payload, length, now_ms,
                                 transport->reply, sizeof(transport->reply));
    if (result == DATAGRAM_WOULD_BLOCK && transport->alternate_state == ALTERNATE_RETIRING) {
        RouteSender previous{transport, transport->alternate_backend, &transport->alternate_turn};
        return peer_route_send(&peer->route, peer->route.previous, emit, &previous, payload, length, now_ms,
                                transport->reply, sizeof(transport->reply));
    }
    return result;
}

u32 invite_transport_ready_peers(const InviteTransport *transport, u32 now_ms, u32 *relay_mask) {
    u32 ready = 0;
    u32 relayed = 0;
    if (transport) {
        for (u32 index = 0; index < INVITE_MAX_PEERS; index++) {
            int via_relay;
            const auto &peer = transport->peers[index];
            if (peer.present &&
                (peer_route_ready(peer.route.current, now_ms, &via_relay) ||
                 (transport->alternate_state == ALTERNATE_RETIRING &&
                  peer_route_ready(peer.route.previous, now_ms, &via_relay)))) {
                ready |= 1u << index;
                if (via_relay) {
                    relayed |= 1u << index;
                }
            }
        }
    }
    if (relay_mask) {
        *relay_mask = relayed;
    }
    return ready;
}

void invite_transport_close(InviteTransport *transport) {
    if (!transport) {
        return;
    }
    if (transport->backend) {
        turn_client_close(&transport->turn, transport->backend);
    }
    if (transport->alternate_backend) {
        turn_client_close(&transport->alternate_turn, transport->alternate_backend);
        datagram_backend_stop(transport->alternate_backend);
    }
    secure_zero(transport, sizeof(*transport));
}

void invite_transport_virtual_endpoint(u32 token, DatagramEndpoint *endpoint) {
    /* RFC 2544's reserved range identifies native RakNet peers, a process-wide
       token keeps reconnects distinct while direct and relay addresses change */
    datagram_endpoint_ipv4(endpoint, 0xc6120000u | (token & 0x1ffffu), static_cast<u16>((token >> 17) + 1));
}

u32 invite_transport_endpoint_token(const DatagramEndpoint *endpoint) {
    if (!endpoint || endpoint->family != DATAGRAM_IPV4 || !endpoint->port || endpoint->port > 32768 ||
        (endpoint->address_v4 & 0xfffe0000u) != 0xc6120000u) {
        return 0;
    }
    return (static_cast<u32>(endpoint->port - 1) << 17) | (endpoint->address_v4 & 0x1ffffu);
}
