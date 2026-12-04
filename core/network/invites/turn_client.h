#ifndef NUMC3DS_TURN_CLIENT_H
#define NUMC3DS_TURN_CLIENT_H

#include "stun_message.h"
#include "invite_types.h"

enum {
    TURN_MAX_PEER_ADDRESSES = INVITE_MAX_PEERS * INVITE_ROUTE_PATHS,
    TURN_REQUEST_BYTES = 2048,
    TURN_CREDENTIAL_BYTES = 513
};
enum TurnState { TURN_STOPPED, TURN_ALLOCATING, TURN_ACTIVE, TURN_FAILED };
using TurnRandomBytes = int (*)(void *context, u8 *bytes, u32 length);

struct TurnPermission {
    u32 address;
    u32 expires_at;
    u32 refresh_at;
    int active;
};

struct TurnClient {
    TurnState state;
    DatagramEndpoint server;
    u16 alternate_port;
    DatagramEndpoint mapped;
    DatagramEndpoint relayed;
    TurnRandomBytes random;
    void *random_context;
    char username[TURN_CREDENTIAL_BYTES];
    char password[TURN_CREDENTIAL_BYTES];
    char realm[129];
    char nonce[TURN_CREDENTIAL_BYTES];
    u8 key[16];
    int authenticated;
    u8 transaction[STUN_TRANSACTION_BYTES];
    u8 request[TURN_REQUEST_BYTES];
    u32 request_length;
    u16 method;
    u8 attempts;
    u8 challenges;
    int request_authenticated;
    int error_code;
    int send_error;
    u32 responses;
    u32 next_send;
    u32 expires_at;
    u32 refresh_at;
    u32 keepalive_at;
    u16 permission_count;
    u8 requested_count;
    TurnPermission permissions[TURN_MAX_PEER_ADDRESSES];
    u32 requested_addresses[TURN_MAX_PEER_ADDRESSES];
};

/* only one network worker uses this client and its borrowed backend */
int turn_client_init(TurnClient *client, const DatagramEndpoint *server, const char *username, const char *password,
                     TurnRandomBytes random, void *random_context, u32 now_ms);
int turn_client_set_peers(TurnClient *client, const DatagramEndpoint *peers, u32 count, u32 now_ms);
void turn_client_tick(TurnClient *client, DatagramBackend *backend, u32 now_ms);
/* returns one for TURN server traffic, including malformed or unrelated replies
   a nonempty payload view is borrowed until the receive buffer is reused and must
   still pass peer packet authentication before delivery to the game */
int turn_client_receive(TurnClient *client, const DatagramEndpoint *source, const void *packet, u32 length, u32 now_ms,
                        DatagramEndpoint *peer, const u8 **payload, u32 *payload_length);
int turn_client_send(TurnClient *client, DatagramBackend *backend, const DatagramEndpoint *peer, const void *payload,
                     u32 length, void *scratch, u32 capacity, u32 now_ms);
/* Best-effort allocation release, then the stored credentials are erased */
void turn_client_close(TurnClient *client, DatagramBackend *backend);

#endif
