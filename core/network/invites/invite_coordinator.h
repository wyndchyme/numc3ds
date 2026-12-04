#include <atomic>
#ifndef NUMC3DS_INVITE_COORDINATOR_H
#define NUMC3DS_INVITE_COORDINATOR_H

#include "invite_code.h"
#include "invite_types.h"
#include "../platform/https_client.h"

enum InviteControlOperation {
    INVITE_CREATE,
    INVITE_ROTATE,
    INVITE_JOIN,
    INVITE_HOST_READ,
    INVITE_HOST_PUBLISH,
    INVITE_GUEST_READ,
    INVITE_GUEST_PUBLISH,
    INVITE_HOST_TURN,
    INVITE_GUEST_TURN,
    INVITE_CLOSE,
    INVITE_LEAVE,
    INVITE_HOST_CAPACITY
};

struct InviteControlRequest {
    InviteControlOperation operation;
    InviteSessionCredentials session;
    char code[INVITE_CODE_BYTES];
    char nonce[33];
    u8 capacity;
    u8 candidate_count;
    InviteCandidate candidates[INVITE_MAX_CANDIDATES];
    std::atomic<u32> cancel;
};

struct InviteControlReply {
    InviteSessionCredentials session;
    char code[INVITE_CODE_BYTES];
    u64 expires_at;
    u64 server_time;
    DatagramEndpoint turn_server;
    u8 peer_count;
    InvitePeerDescription peers[INVITE_MAX_PEERS];
    u8 host_candidate_count;
    InviteCandidate host_candidates[INVITE_MAX_CANDIDATES];
    InviteTurnCredentials turn;
    u32 http_status;
    s32 platform_error;
    s32 tls_error;
    HttpsResult https_result;
    HttpsOperation https_operation;
    bool relay_dns_failed;
};

/* Blocking SDK-worker call, the caller keeps both records alive until it returns */
int invite_coordinator_request(const InviteControlRequest *request, InviteControlReply *reply);

#endif
