#ifndef NUMC3DS_PEER_PACKET_H
#define NUMC3DS_PEER_PACKET_H

#include "../protocol/types.h"
#include "../auth/bearssl/inc/bearssl_hmac.h"

enum {
    PEER_PACKET_KEY_BYTES = 32,
    PEER_PACKET_VERSION = 2,
    PEER_PACKET_HEADER_BYTES = 16,
    PEER_PACKET_TAG_BYTES = 16,
    PEER_PACKET_PAYLOAD_LIMIT = 1360,
    PEER_PACKET_WIRE_LIMIT = PEER_PACKET_HEADER_BYTES + PEER_PACKET_PAYLOAD_LIMIT + PEER_PACKET_TAG_BYTES,
    PEER_PACKET_HOST = 1,
    PEER_PACKET_GUEST = 2,
    PEER_PACKET_PROBE = 1,
    PEER_PACKET_PROBE_REPLY = 2,
    PEER_PACKET_DATA = 3
};

struct PeerPacketAuth {
    br_hmac_key_context key;
    u8 role;
    u8 slot;
    u64 sent;
    u64 received;
    u64 replay_window;
};

/* one authenticator per peer, used by its session worker across route changes
   Reconnect with a fresh coordinator key, HMAC covers the routing envelope;
   MCPE AES encrypts gameplay, input and output buffers must not overlap */
int peer_packet_init(PeerPacketAuth *auth, const u8 key[PEER_PACKET_KEY_BYTES], u8 role, u8 slot);
void peer_packet_clear(PeerPacketAuth *auth);
int peer_packet_seal(PeerPacketAuth *auth, u8 type, const void *payload, u32 length, void *output, u32 capacity,
                     u32 *written);
int peer_packet_open(PeerPacketAuth *auth, const void *packet, u32 length, u8 *type, void *output, u32 capacity,
                     u32 *written);

#endif
