#ifndef NUMC3DS_CRYPTO_H
#define NUMC3DS_CRYPTO_H

#include "../protocol/types.h"
#include "bearssl/inc/bearssl_hash.h"

enum {
    CRYPTO_SHA256_BYTES = 32,
    CRYPTO_AES256_KEY_BYTES = 32,
    CRYPTO_AES_BLOCK_BYTES = 16,
    CRYPTO_CHECKSUM_BYTES = 8,
};

enum CryptoResult { CRYPTO_OK = 0, CRYPTO_INVALID_ARGUMENT = -1, CRYPTO_NOT_INITIALIZED = -2 };

using Sha256Context = br_sha256_context;

struct Aes256Cfb8Context {
    union {
        u8 round_keys[240];
        u32 round_keys32[60];
    };
    u8 feedback[CRYPTO_AES_BLOCK_BYTES];
    u8 initialized;
};

void sha256_init(Sha256Context *context);
void sha256_update(Sha256Context *context, const void *data, u32 length);
void sha256_final(Sha256Context *context, u8 output[CRYPTO_SHA256_BYTES]);

int aes256_cfb8_init(Aes256Cfb8Context *context, const u8 key[CRYPTO_AES256_KEY_BYTES],
                     const u8 iv[CRYPTO_AES_BLOCK_BYTES]);
int aes256_cfb8_encrypt(Aes256Cfb8Context *context, const void *input, void *output, u32 length);
int aes256_cfb8_decrypt(Aes256Cfb8Context *context, const void *input, void *output, u32 length);

#endif
