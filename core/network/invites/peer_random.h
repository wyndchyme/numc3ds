#ifndef NUMC3DS_PEER_RANDOM_H
#define NUMC3DS_PEER_RANDOM_H

#include "../protocol/types.h"
#include "../auth/bearssl/inc/bearssl_rand.h"

enum { PEER_RANDOM_SEED_BYTES = 48, PEER_RANDOM_BUFFER_BYTES = 256, PEER_RANDOM_MAX_REQUEST_BYTES = 64 };

struct PeerRandom {
    br_hmac_drbg_context generator;
    u8 bytes[PEER_RANDOM_BUFFER_BYTES];
    u32 position;
    int initialized;
};

/* seed once from system entropy, only one worker uses the generator, and that worker clears it */
int peer_random_init(PeerRandom *random, const u8 seed[PEER_RANDOM_SEED_BYTES]);
int peer_random_fill(void *context, u8 *bytes, u32 length);

#endif
