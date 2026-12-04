#ifndef NUMC3DS_SERVER_PACK_IDENTITY_H
#define NUMC3DS_SERVER_PACK_IDENTITY_H

#include "conversion/pack_stack_fingerprint.h"

int server_pack_identity(const PackAssetLayer *layers, const char *const *geometry, u32 count,
                         const char *base_geometry, u8 key[32]);

#endif
