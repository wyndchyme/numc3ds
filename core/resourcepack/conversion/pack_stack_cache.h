#ifndef NUMC3DS_PACK_STACK_CACHE_H
#define NUMC3DS_PACK_STACK_CACHE_H

#include "pack_geometry_merge.h"

enum { PACK_STACK_MAX_LAYERS = 192 };

struct PackStackRecipe {
    const PackAssetLayer *assets;
    const u8 (*layer_digests)[32];
    u32 layer_count;
    const PackGeometryLayer *geometry;
    const u8 (*geometry_digests)[32];
    u32 geometry_count;
};

struct PackStackCache;

/* Layer digests identify metadata, geometry, and effective texture sources
   Recipe arrays and contexts remain borrowed until close */
PackStackCache *pack_stack_cache_begin(const PackStackRecipe *recipe);
int pack_stack_cache_step(PackStackCache *cache);
const char *pack_stack_cache_path(const PackStackCache *cache);
void pack_stack_cache_close(PackStackCache *cache);

#endif
