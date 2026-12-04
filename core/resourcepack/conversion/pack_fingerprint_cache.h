#ifndef NUMC3DS_PACK_FINGERPRINT_CACHE_H
#define NUMC3DS_PACK_FINGERPRINT_CACHE_H

#include "pack_stack_cache.h"

struct PackFingerprintRecord {
    u32 revision;
    u32 layer_count;
    u32 geometry_count;
    u8 layer_digests[PACK_STACK_MAX_LAYERS][32];
    u8 geometry_digests[PACK_STACK_MAX_LAYERS][32];
    u32 geometry_layers[PACK_STACK_MAX_LAYERS];
};

int pack_fingerprint_cache_read(const u8 key[32], PackFingerprintRecord *record);
void pack_fingerprint_cache_write(const u8 key[32], PackFingerprintRecord *record);

#endif
