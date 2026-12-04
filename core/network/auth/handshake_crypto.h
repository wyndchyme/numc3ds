#ifndef NUMC3DS_HANDSHAKE_CRYPTO_H
#define NUMC3DS_HANDSHAKE_CRYPTO_H

#include "identity.h"
#include "crypto.h"

int handshake_derive_key(const Identity *identity, const char *server_public_key_pem, u32 server_public_key_pem_length,
                         const u8 salt[16], u8 key[CRYPTO_AES256_KEY_BYTES]);

#endif
