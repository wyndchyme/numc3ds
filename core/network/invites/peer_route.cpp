#include "../../util/secure_zero.h"
#include "peer_route.h"

enum { RELAY_DELAY_MS = 2000, PROBE_INTERVAL_MS = 1000, PROBE_TIMEOUT_MS = 3000 };

static int due(u32 now, u32 deadline) {
    return static_cast<s32>(now - deadline) >= 0;
}

static int private_address(u32 address) {
    return (address >> 24) == 10 || (address >> 20) == 0xac1 || (address >> 16) == 0xc0a8 || (address >> 16) == 0xa9fe;
}

int peer_route_init(PeerRoute *route, const u8 key[32], u8 role, u8 slot, TurnRandomBytes random, void *random_context,
                    u32 now_ms) {
    if (!route || !random) {
        return 0;
    }
    zero(route, sizeof(*route));
    if (!peer_packet_init(&route->auth, key, role, slot)) {
        return 0;
    }
    route->random = random;
    route->random_context = random_context;
    route->started_at = now_ms;
    return 1;
}

static const PeerRoutePath *matching_path(const PeerRoutePaths &paths, const DatagramEndpoint *endpoint, int via_relay) {
    for (u32 index = 0; index < paths.count; index++) {
        if (paths.entries[index].via_relay == via_relay &&
            datagram_endpoint_equal(&paths.entries[index].endpoint, endpoint)) {
            return &paths.entries[index];
        }
    }
    return nullptr;
}

int peer_route_candidates(PeerRoutePaths &paths, const InviteCandidate *candidates, u32 count, u32 now_ms) {
    if (count > INVITE_MAX_CANDIDATES || (count && !candidates)) {
        return 0;
    }
    PeerRoutePath updated[PEER_ROUTE_PATHS];
    u32 count_updated = 0;
    for (u32 index = 0; index < count; index++) {
        const InviteCandidate *candidate = &candidates[index];
        u32 first = candidate->endpoint.address_v4 >> 24;
        if (static_cast<u32>(candidate->kind) > INVITE_CANDIDATE_RELAY || candidate->endpoint.family != DATAGRAM_IPV4 ||
            !candidate->endpoint.port || !first || first == 127 || first >= 224) {
            return 0;
        }
        for (u32 relay = 0; relay < 2; relay++) {
            if (relay && private_address(candidate->endpoint.address_v4)) {
                continue;
            }
            PeerRoutePath *path = &updated[count_updated++];
            const PeerRoutePath *previous = matching_path(paths, &candidate->endpoint, relay);
            if (previous) {
                *path = *previous;
                path->learned = 0;
            } else {
                zero(path, sizeof(*path));
                path->endpoint = candidate->endpoint;
                path->via_relay = relay;
                path->probe_at = now_ms;
            }
            path->priority = static_cast<u8>(candidate->kind + relay * 4);
            path->uses_relay = relay || candidate->kind == INVITE_CANDIDATE_RELAY;
        }
    }
    for (u32 index = 0; index < paths.count; index++) {
        const PeerRoutePath *learned = &paths.entries[index];
        if (!learned->learned) {
            continue;
        }
        u32 matching = 0;
        while (matching < count_updated && (updated[matching].via_relay != learned->via_relay ||
                                    !datagram_endpoint_equal(&updated[matching].endpoint, &learned->endpoint))) {
            matching++;
        }
        if (matching == count_updated) {
            updated[count_updated++] = *learned;
        }
    }
    cp(paths.entries, updated, count_updated * sizeof(updated[0]));
    paths.count = static_cast<u8>(count_updated);
    return 1;
}

static const PeerRoutePath *best_path(const PeerRoutePaths &paths, u32 now) {
    const PeerRoutePath *best = nullptr;
    for (u32 index = 0; index < paths.count; index++) {
        const PeerRoutePath *path = &paths.entries[index];
        if (path->confirmed && static_cast<u32>(now - path->confirmed_at) < PEER_ROUTE_FRESH_MS &&
            (!best || path->priority < best->priority)) {
            best = path;
        }
    }
    return best;
}

int peer_route_ready(const PeerRoutePaths &paths, u32 now_ms, int *uses_relay) {
    const PeerRoutePath *path = best_path(paths, now_ms);
    if (uses_relay) {
        *uses_relay = path ? path->uses_relay : 0;
    }
    return path != nullptr;
}

static int send_packet(PeerRoute *route, PeerRouteEmit emit, void *context, const PeerRoutePath *path, u8 type,
                       const void *payload, u32 length, void *scratch, u32 capacity) {
    u32 written;
    if (!peer_packet_seal(&route->auth, type, payload, length, scratch, capacity, &written)) {
        return DATAGRAM_TOO_LARGE;
    }
    return emit(context, &path->endpoint, path->via_relay, scratch, written);
}

void peer_route_tick(PeerRoute *route, PeerRoutePaths &paths, PeerRouteEmit emit, void *context, u32 now_ms, void *scratch, u32 capacity) {
    if (!route || !emit || !scratch) {
        return;
    }
    for (u32 index = 0; index < paths.count; index++) {
        PeerRoutePath *path = &paths.entries[index];
        if (!due(now_ms, path->probe_at) ||
            (path->uses_relay && static_cast<u32>(now_ms - route->started_at) < RELAY_DELAY_MS)) {
            continue;
        }
        if (!path->pending || static_cast<u32>(now_ms - path->challenge_at) >= PROBE_TIMEOUT_MS) {
            if (!route->random(route->random_context, path->challenge, sizeof(path->challenge))) {
                continue;
            }
            path->pending = 1;
            path->challenge_at = now_ms;
        }
        int sent = send_packet(route, emit, context, path, PEER_PACKET_PROBE, path->challenge, sizeof(path->challenge),
                               scratch, capacity);
        path->probe_at = now_ms + (sent == DATAGRAM_OK ? PROBE_INTERVAL_MS : 50);
    }
}

int peer_route_send(PeerRoute *route, const PeerRoutePaths &paths, PeerRouteEmit emit, void *context,
                    const void *payload, u32 length, u32 now_ms, void *scratch, u32 capacity) {
    if (!route || !emit || !payload || !length || !scratch) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    const PeerRoutePath *path = best_path(paths, now_ms);
    if (!path) {
        return DATAGRAM_WOULD_BLOCK;
    }
    return send_packet(route, emit, context, path, PEER_PACKET_DATA, payload, length, scratch, capacity);
}

static PeerRoutePath *receive_path(PeerRoutePaths &paths, const DatagramEndpoint *source, int via_relay, u32 now_ms) {
    if (source->family != DATAGRAM_IPV4 || !source->port || !(source->address_v4 >> 24) ||
        (source->address_v4 >> 24) == 127 || (source->address_v4 >> 24) >= 224) {
        return nullptr;
    }
    PeerRoutePath *learned = nullptr;
    for (u32 index = 0; index < paths.count; index++) {
        PeerRoutePath *path = &paths.entries[index];
        if (path->via_relay != via_relay) {
            continue;
        }
        if (datagram_endpoint_equal(&path->endpoint, source)) {
            return path;
        }
        if (path->learned) {
            learned = path;
        }
    }
    /* authenticated probes reveal peer-reflexive NAT mappings, keep one learned
       mapping per local transport without replacing coordinator candidates */
    if (!learned) {
        if (paths.count == PEER_ROUTE_PATHS) {
            return nullptr;
        }
        learned = &paths.entries[paths.count++];
    }
    zero(learned, sizeof(*learned));
    learned->learned = 1;
    learned->endpoint = *source;
    learned->via_relay = !!via_relay;
    learned->uses_relay = !!via_relay;
    if (via_relay) {
        learned->priority = 5;
    } else {
        learned->priority = private_address(source->address_v4) ? 0 : 1;
    }
    learned->probe_at = now_ms;
    return learned;
}

int peer_route_receive(PeerRoute *route, PeerRoutePaths &paths, PeerRouteEmit emit, void *context,
                       const DatagramEndpoint *source,
                       int via_relay, const void *packet, u32 length, u32 now_ms, void *payload, u32 payload_capacity,
                       u32 *payload_length, void *scratch, u32 scratch_capacity) {
    if (payload_length) {
        *payload_length = 0;
    }
    if (!route || !emit || !source || !payload_length || static_cast<u32>(via_relay) > 1) {
        return 0;
    }
    u8 type;
    u32 received;
    if (!peer_packet_open(&route->auth, packet, length, &type, payload, payload_capacity, &received)) {
        return 0;
    }
    PeerRoutePath *path = receive_path(paths, source, via_relay, now_ms);
    if (!path) {
        return 0;
    }
    /* authenticated traffic on a confirmed path keeps it fresh, under load, probe replies can arrive after the
       freshness window even though game data still flows, and a stale route makes every send fail */
    if (path->confirmed && type != PEER_PACKET_PROBE_REPLY) {
        path->confirmed_at = now_ms;
    }
    if (type == PEER_PACKET_DATA) {
        *payload_length = received;
        return 1;
    }
    if (type == PEER_PACKET_PROBE) {
        send_packet(route, emit, context, path, PEER_PACKET_PROBE_REPLY, payload, received, scratch, scratch_capacity);
    } else if (path->pending) {
        u8 difference = 0;
        for (u32 index = 0; index < sizeof(path->challenge); index++) {
            difference |= static_cast<const u8 *>(payload)[index] ^ path->challenge[index];
        }
        if (!difference && static_cast<u32>(now_ms - path->challenge_at) < PROBE_TIMEOUT_MS) {
            path->pending = 0;
            path->confirmed = 1;
            path->confirmed_at = now_ms;
        }
    }
    return 0;
}

void peer_route_clear(PeerRoute *route) {
    if (route) {
        secure_zero(route, sizeof(*route));
    }
}
