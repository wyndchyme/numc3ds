#ifndef NUMC3DS_LEAF_DEPTH_CACHE_H
#define NUMC3DS_LEAF_DEPTH_CACHE_H

enum { LEAF_DEPTH_SIDE = 18, LEAF_DEPTH_WORDS = (18 * 18 * 18 + 31) / 32 };

struct LeafDepthCache {
    unsigned known[LEAF_DEPTH_WORDS];
    unsigned deep[LEAF_DEPTH_WORDS];
};

LeafDepthCache *leaf_depth_cache_get(void *region_cache);
int leaf_depth_cache_install();
void leaf_depth_cache_reset(void *region_cache);
int leaf_depth_cache_index(const void *region_cache, const int *position);

#endif
