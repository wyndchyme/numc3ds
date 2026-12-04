#ifndef NUMC3DS_INVITE_TRANSPORT_H
#define NUMC3DS_INVITE_TRANSPORT_H

#include "peer_route.h"
#include "peer_random.h"

enum InviteAllocationState { ALTERNATE_IDLE, ALTERNATE_ALLOCATING, ALTERNATE_RETIRING };

struct InviteTransportPeer {
    InvitePeerDescription identity;
    PeerRoute route;
    u8 present;
    u32 token;
};

struct InviteTransport {
    DatagramBackend *backend;
    PeerRandom random;
    TurnClient turn;
    TurnClient alternate_turn;
    DatagramBackend *alternate_backend;
    u8 alternate_state;
    u32 alternate_deadline;
    u32 generation;
    u8 receive_cursor;
    InviteTransportPeer peers[INVITE_MAX_PEERS];
    InviteCandidate candidates[INVITE_MAX_CANDIDATES];
    u8 candidate_count;
    u8 role;
    u32 now_ms;
    u8 wire[1492];
    u8 reply[1492];
    u8 relay[1492];
};

/* use from one worker with a started UDP backend that outlives the transport
   Init consumes seed once. packet buffers remain in transport */
int invite_transport_init(InviteTransport *transport, DatagramBackend *backend, u8 role,
                          const DatagramEndpoint *turn_server, const InviteTurnCredentials *credentials,
                          const u8 seed[PEER_RANDOM_SEED_BYTES], u32 now_ms);
int invite_transport_set_peers(InviteTransport *transport, const InvitePeerDescription *peers, u32 count, u32 now_ms);
int invite_transport_renew(InviteTransport *transport, DatagramBackend *backend, const DatagramEndpoint *server,
                           const InviteTurnCredentials *credentials, u32 now_ms);
void invite_transport_tick(InviteTransport *transport, u32 now_ms);
/* True once the active relay has failed and no renewal can replace it */
int invite_transport_failed(const InviteTransport *transport);
int invite_transport_receive(InviteTransport *transport, u8 *slot, void *payload, u32 capacity, u32 *length,
                             u32 now_ms);
int invite_transport_send(InviteTransport *transport, u8 slot, const void *payload, u32 length, u32 now_ms);
u32 invite_transport_ready_peers(const InviteTransport *transport, u32 now_ms, u32 *relay_mask);
void invite_transport_close(InviteTransport *transport);
void invite_transport_virtual_endpoint(u32 token, DatagramEndpoint *endpoint);
u32 invite_transport_endpoint_token(const DatagramEndpoint *endpoint);

#endif
