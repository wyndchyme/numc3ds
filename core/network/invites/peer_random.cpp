#include "../../util/secure_zero.h"
#include "peer_random.h"

int peer_random_init(PeerRandom *random, const u8 seed[PEER_RANDOM_SEED_BYTES]) {
    if (!random || !seed) {
        return 0;
    }
    br_hmac_drbg_init(&random->generator, &br_sha256_vtable, seed, PEER_RANDOM_SEED_BYTES);
    random->position = sizeof(random->bytes);
    random->initialized = 1;
    return 1;
}

int peer_random_fill(void *context, u8 *bytes, u32 length) {
    PeerRandom *random = static_cast<PeerRandom *>(context);
    if (!random || !random->initialized || !bytes || !length || length > PEER_RANDOM_MAX_REQUEST_BYTES) {
        return 0;
    }
    for (u32 index = 0; index < length; index++) {
        if (random->position == sizeof(random->bytes)) {
            br_hmac_drbg_generate(&random->generator, random->bytes, sizeof(random->bytes));
            random->position = 0;
        }
        bytes[index] = random->bytes[random->position];
        random->bytes[random->position++] = 0;
    }
    return 1;
}
