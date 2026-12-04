#ifndef NUMC3DS_PACK_ASSET_FINGERPRINT_H
#define NUMC3DS_PACK_ASSET_FINGERPRINT_H
#include "pack_asset_reader.h"
/* returns 1 for a trusted content identity, 0 for absence, -1 for failure,
   and -2 when the reader requires ordinary content hashing */
int pack_asset_fingerprint(const PackAssetLayer *layer, const char *path, u8 digest[32]);
#endif
