#include "handshake_crypto.h"

int handshake_derive_key(const Identity *identity, const char *server_public_key_pem, u32 server_public_key_pem_length,
                         const u8 salt[16], u8 key[CRYPTO_AES256_KEY_BYTES]) {
    u8 public_key[P384_PUBLIC_BYTES];
    u8 shared_secret[P384_SHARED_SECRET_BYTES];
    Sha256Context hash;
    if (!identity || !server_public_key_pem || !server_public_key_pem_length || !salt || !key ||
        !p384_public_from_pem(server_public_key_pem, server_public_key_pem_length, public_key) ||
        !p384_shared_secret(identity->private_key, public_key, shared_secret)) {
        return 0;
    }
    sha256_init(&hash);
    sha256_update(&hash, salt, 16u);
    sha256_update(&hash, shared_secret, sizeof(shared_secret));
    sha256_final(&hash, key);
    return 1;
}
