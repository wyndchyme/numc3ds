#ifndef NUMC3DS_INVITE_DATA_WORKER_H
#define NUMC3DS_INVITE_DATA_WORKER_H

#include "invite_transport.h"

enum InviteDataState {
    INVITE_DATA_IDLE,
    INVITE_DATA_PREPARED,
    INVITE_DATA_STARTING,
    INVITE_DATA_ACTIVE,
    INVITE_DATA_STOPPING,
    INVITE_DATA_FAILED
};

enum InviteDataFailure {
    INVITE_DATA_FAILURE_NONE,
    INVITE_DATA_FAILURE_SETUP,
    INVITE_DATA_FAILURE_PEER_CONFIG,
    INVITE_DATA_FAILURE_RELAY,
    INVITE_DATA_FAILURE_RECEIVE,
    INVITE_DATA_FAILURE_SEND,
    INVITE_DATA_FAILURE_POLL,
    INVITE_DATA_FAILURE_WORKER
};

struct InviteDataStatus {
    InviteDataState state;
    u32 ready_mask;
    u32 relay_mask;
    u8 candidate_count;
    InviteCandidate candidates[INVITE_MAX_CANDIDATES];
    InviteDataFailure failure;
    int relay_error;
    u32 generation;
    u8 renewing;
    u32 peer_tokens[INVITE_MAX_PEERS];
};

/* Main-thread session lifecycle, prepare initializes SOC before HTTP/DNS jobs
   can use it, start transfers a copied configuration to the network worker */
int invite_data_prepare();
int invite_data_start(u8 role, const DatagramEndpoint *server, const InviteTurnCredentials *credentials);
int invite_data_renew(const DatagramEndpoint *server, const InviteTurnCredentials *credentials);
int invite_data_set_peers(const InvitePeerDescription *peers, u32 count);
int invite_data_status(InviteDataStatus *status);
void invite_data_stop();
/* Socket-adapter operations may run on native RakNet threads */
int invite_data_active();
int invite_data_send(u32 token, const void *bytes, u32 length);
int invite_data_receive(u32 *token, void *bytes, u32 capacity, u32 *length);

#endif
