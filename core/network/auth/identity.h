#ifndef NUMC3DS_IDENTITY_H
#define NUMC3DS_IDENTITY_H

#include "p384.h"

enum {
    IDENTITY_PUBLIC_KEY_PEM_CAPACITY = 224,
};

struct Identity {
    u8 private_key[P384_PRIVATE_BYTES];
    u8 public_key[P384_PUBLIC_BYTES];
    u8 uuid[16];
    u8 client_random_id[8];
    char public_key_pem[IDENTITY_PUBLIC_KEY_PEM_CAPACITY];
    u32 public_key_pem_length;
};

int identity_get(Identity **identity);
[[nodiscard]] int identity_random_bytes(u8 *output, u32 length);

#endif
