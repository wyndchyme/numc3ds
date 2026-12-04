#ifndef NUMC3DS_INVITE_TYPES_H
#define NUMC3DS_INVITE_TYPES_H

#include "../platform/datagram_backend.h"
#include "../player_limits.h"

enum {
    INVITE_MAX_CANDIDATES = 4,
    INVITE_MAX_PEERS = NETWORK_MAX_REMOTE_PLAYERS,
    INVITE_ROUTE_PATHS = INVITE_MAX_CANDIDATES * 2 + 2,
    INVITE_TURN_CREDENTIAL_BYTES = 513
};
static_assert(INVITE_MAX_PEERS < 32, "Invite peer masks fit in a 32-bit word");
enum InviteCandidateKind { INVITE_CANDIDATE_HOST, INVITE_CANDIDATE_MAPPED, INVITE_CANDIDATE_RELAY };

struct InviteCandidate {
    InviteCandidateKind kind;
    DatagramEndpoint endpoint;
};

struct InvitePeerDescription {
    char id[33];
    u8 slot;
    u8 packet_key[32];
    u8 candidate_count;
    InviteCandidate candidates[INVITE_MAX_CANDIDATES];
};

struct InviteTurnCredentials {
    char host[96];
    u16 port;
    char username[INVITE_TURN_CREDENTIAL_BYTES];
    char password[INVITE_TURN_CREDENTIAL_BYTES];
    u64 expires_at;
};

struct InviteSessionCredentials {
    char room[33];
    char token[65];
    char peer_id[33];
    u8 slot;
    u8 packet_key[32];
};

#endif
