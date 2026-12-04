#ifndef NUMC3DS_PACK_STACK_FINGERPRINT_H
#define NUMC3DS_PACK_STACK_FINGERPRINT_H

#include "pack_stack_cache.h"

struct PackStackFingerprint;

/* readers and their contexts remain borrowed through stack compilation */
PackStackFingerprint *pack_stack_fingerprint_begin(const PackAssetLayer *layers, const char *const *geometry_paths,
                                                   u32 count, const PackGeometryLayer *base_geometry);
int pack_stack_fingerprint_step(PackStackFingerprint *fingerprint);
void pack_stack_fingerprint_use_cache(PackStackFingerprint *fingerprint, const u8 key[32]);
const PackStackRecipe *pack_stack_fingerprint_recipe(const PackStackFingerprint *fingerprint);
void pack_stack_fingerprint_close(PackStackFingerprint *fingerprint);

#endif
