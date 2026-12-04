#ifndef NUMC3DS_BLOCK_REGION_CACHE_H
#define NUMC3DS_BLOCK_REGION_CACHE_H

#include "../../seams.h"
#include "../../world/world_views.h"

/* BlockRegionCache layout read by the face-mask and leaf-occlusion fast paths, the cache starts with the block
   position of its first cell */
enum {
    BLOCK_REGION_CACHE_BLOCKS = 0xFA4, /* words */
    BLOCK_REGION_CACHE_SIZE = 20,
    BLOCK_REGION_CACHE_SOURCE = 0x0C,
};

struct BlockRegionPos {
    int x, y, z;
};

/* returns the cached block at p, or BlockRegionCache::getBlock's result when the cell is unresolved or above the
   source height */
static inline void *block_region_cache_block(unsigned char *cache, const BlockRegionPos *p) {
    const int *origin = reinterpret_cast<const int *>(cache);
    const BlockSourceView *source =
        *reinterpret_cast<const BlockSourceView *const *>(cache + BLOCK_REGION_CACHE_SOURCE);
    if (static_cast<unsigned>(p->y) < static_cast<unsigned>(source->height)) {
        void *block = reinterpret_cast<void **>(
            cache)[BLOCK_REGION_CACHE_BLOCKS + (p->z - origin[2]) +
                   ((p->y - origin[1]) + (p->x - origin[0]) * BLOCK_REGION_CACHE_SIZE) * BLOCK_REGION_CACHE_SIZE];
        if (block != *reinterpret_cast<void *const *>(SEAM_BlockTessellatorCache_unresolvedBlock)) {
            return block;
        }
    }
    return (reinterpret_cast<void *(*)(void *, const BlockRegionPos *)>(SEAM_BlockRegionCache_getBlock))(cache, p);
}

#endif
