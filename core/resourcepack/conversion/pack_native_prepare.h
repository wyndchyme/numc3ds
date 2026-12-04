#ifndef NUMC3DS_PACK_NATIVE_PREPARE_H
#define NUMC3DS_PACK_NATIVE_PREPARE_H
#include "../../rt.h"
#include "pack_file_digests.h"

struct PackNativeInventory {
    u32 *hashes;
    u32 count;
    u64 bytes;
    PackFileDigests *files;
};

/* Adapt Bedrock JSON metadata and cache geometry from preconverted 3DST assets */
int pack_native_prepare_inventory(const char *directory, const char *uuid, const char *version, u8 digest[32],
                                  int *changed, PackNativeInventory *inventory);

#endif
