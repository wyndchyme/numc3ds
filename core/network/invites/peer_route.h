#ifndef NUMC3DS_PEER_ROUTE_H
#define NUMC3DS_PEER_ROUTE_H

#include "invite_types.h"
#include "peer_packet.h"
#include "turn_client.h"

enum { PEER_ROUTE_PATHS = INVITE_ROUTE_PATHS, PEER_ROUTE_FRESH_MS = 5000 };

struct PeerRoutePath {
    DatagramEndpoint endpoint;
    u8 priority;
    u8 via_relay;
    u8 uses_relay;
    u8 confirmed;
    u8 pending;
    u8 learned;
    u8 challenge[8];
    u32 challenge_at;
    u32 confirmed_at;
    u32 probe_at;
};

struct PeerRoutePaths {
    PeerRoutePath entries[PEER_ROUTE_PATHS];
    u8 count;
};

struct PeerRoute {
    PeerPacketAuth auth;
    PeerRoutePaths current;
    PeerRoutePaths previous;
    u32 started_at;
    TurnRandomBytes random;
    void *random_context;
};

/* emit returns a DatagramResult and borrows the packet through return */
using PeerRouteEmit = int (*)(void *context, const DatagramEndpoint *destination, int via_relay, const void *packet,
                              u32 length);

int peer_route_init(PeerRoute *route, const u8 key[32], u8 role, u8 slot, TurnRandomBytes random, void *random_context,
                    u32 now_ms);
int peer_route_candidates(PeerRoutePaths &paths, const InviteCandidate *candidates, u32 count, u32 now_ms);
void peer_route_tick(PeerRoute *route, PeerRoutePaths &paths, PeerRouteEmit emit, void *context, u32 now_ms,
                     void *scratch, u32 capacity);
int peer_route_ready(const PeerRoutePaths &paths, u32 now_ms, int *uses_relay);
int peer_route_send(PeerRoute *route, const PeerRoutePaths &paths, PeerRouteEmit emit, void *context,
                    const void *payload, u32 length, u32 now_ms, void *scratch, u32 capacity);
/* the caller provides separate wire, payload and reply scratch buffers, returns one only for authenticated game
   data, probes are consumed internally */
int peer_route_receive(PeerRoute *route, PeerRoutePaths &paths, PeerRouteEmit emit, void *context,
                       const DatagramEndpoint *source,
                       int via_relay, const void *packet, u32 length, u32 now_ms, void *payload, u32 payload_capacity,
                       u32 *payload_length, void *scratch, u32 scratch_capacity);
void peer_route_clear(PeerRoute *route);

#endif
