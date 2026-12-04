#include "identity.h"
#include "crypto.h"
#include "../platform/console_identity.h"
#include "../platform/ssl_entropy.h"

constinit static Identity identity{};
constinit static int identity_ready{};

static int build_player_uuid(u8 uuid[16]) {
    static const char domain[] = "NuMC3DS.player.uuid.v1";
    u64 console_id;
    if (!console_identity_read(&console_id)) {
        return 0;
    }
    u8 encoded[8];
    for (u32 index = 0; index < sizeof(encoded); index++) {
        encoded[index] = static_cast<u8>(console_id >> (8 * index));
    }
    Sha256Context context;
    u8 digest[CRYPTO_SHA256_BYTES];
    sha256_init(&context);
    sha256_update(&context, domain, sizeof(domain) - 1);
    sha256_update(&context, encoded, sizeof(encoded));
    sha256_final(&context, digest);
    for (u32 index = 0; index < 16; index++) {
        uuid[index] = digest[index];
    }
    /* UUID version 8 reserves the payload format for this application */
    uuid[6] = static_cast<u8>((uuid[6] & 0x0fu) | 0x80u);
    uuid[8] = static_cast<u8>((uuid[8] & 0x3fu) | 0x80u);
    return 1;
}

static int build_public_key_pem(Identity *value) {
    if (!value) {
        return 0;
    }
    u32 encoded_length;
    if (!p384_public_to_base64(value->public_key, value->public_key_pem, sizeof(value->public_key_pem), &encoded_length)) {
        return 0;
    }
    value->public_key_pem_length = encoded_length;
    value->public_key_pem[encoded_length] = 0;
    return 1;
}

int identity_random_bytes(u8 *output, u32 length) {
    if (!output || !length) {
        return 0;
    }
    return ssl_entropy_fill(output, length);
}

int identity_get(Identity **output) {
    if (!output) {
        return 0;
    }
    if (!identity_ready) {
        if (!build_player_uuid(identity.uuid) || !p384_generate_private(identity.private_key) ||
            !p384_public_from_private(identity.private_key, identity.public_key) ||
            !identity_random_bytes(identity.client_random_id, sizeof(identity.client_random_id)) ||
            !build_public_key_pem(&identity)) {
            return 0;
        }
        identity_ready = 1;
    }
    *output = &identity;
    return 1;
}
