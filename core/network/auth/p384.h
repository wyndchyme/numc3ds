#ifndef NUMC3DS_P384_H
#define NUMC3DS_P384_H

#include "../protocol/types.h"

enum {
    P384_PRIVATE_BYTES = 48,
    P384_PUBLIC_BYTES = 97,
    P384_SHARED_SECRET_BYTES = 48,
    P384_SIGNATURE_BYTES = 96,
    P384_DIGEST_BYTES = 48,
    P384_PUBLIC_DER_BYTES = 120,
};

[[nodiscard]] int p384_generate_private(u8 private_key[P384_PRIVATE_BYTES]);
[[nodiscard]] int p384_public_from_private(const u8 private_key[P384_PRIVATE_BYTES], u8 public_key[P384_PUBLIC_BYTES]);
[[nodiscard]] int p384_shared_secret(const u8 private_key[P384_PRIVATE_BYTES],
                                     const u8 peer_public_key[P384_PUBLIC_BYTES],
                                     u8 shared_secret[P384_SHARED_SECRET_BYTES]);
[[nodiscard]] int p384_public_from_pem(const char *pem, u32 pem_length, u8 public_key[P384_PUBLIC_BYTES]);
[[nodiscard]] int p384_public_to_base64(const u8 public_key[P384_PUBLIC_BYTES], char *output, u32 capacity,
                                        u32 *length);
[[nodiscard]] int p384_sign_sha384(const u8 private_key[P384_PRIVATE_BYTES], const u8 digest[P384_DIGEST_BYTES],
                                   u8 signature[P384_SIGNATURE_BYTES]);
[[nodiscard]] int p384_verify_sha384(const u8 public_key[P384_PUBLIC_BYTES], const u8 digest[P384_DIGEST_BYTES],
                                     const u8 signature[P384_SIGNATURE_BYTES]);
[[nodiscard]] int p384_sha384(const void *input, u32 input_length, u8 digest[P384_DIGEST_BYTES]);

#endif
