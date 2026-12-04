#ifndef NUMC3DS_PACK_CONTENT_HASH_H
#define NUMC3DS_PACK_CONTENT_HASH_H
#include "../../rt.h"

/* streaming MurmurHash3 x86-128 for mutable local cache change detection
   network integrity and persistent atlas identities continue to use SHA-256 */
struct PackContentHash {
    u32 state[4], length, pending;
    u8 tail[16];
};
void pack_content_hash_init(PackContentHash *hash);
void pack_content_hash_update(PackContentHash *hash, const void *bytes, u32 length);
void pack_content_hash_final(PackContentHash *hash, u8 output[16]);
#endif
