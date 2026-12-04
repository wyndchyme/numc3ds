#ifndef NUMC3DS_PACK_INPUT_CHECKSUMS_H
#define NUMC3DS_PACK_INPUT_CHECKSUMS_H
#include "../../network/auth/crypto.h"
enum { PACK_INPUT_SHA256 = 1, PACK_INPUT_CRC32 = 2 };
struct PackInputChecksums {
    Sha256Context sha;
    u8 digest[32];
    u32 crc, flags;
};
void pack_input_checksums_begin(PackInputChecksums *state, u32 flags);
void pack_input_checksums_update(PackInputChecksums *state, const void *bytes, u32 count);
void pack_input_checksums_finish(PackInputChecksums *state);
#endif
