#ifndef NUMC3DS_SMALL_BLOCK_CACHE_H
#define NUMC3DS_SMALL_BLOCK_CACHE_H

/* Recycles freed small blocks of the main game heap without returning them to the SDK free list */
int small_block_cache_install();

struct SmallBlockCacheStats {
    unsigned long hits, cached_bytes;
};
/* allocations served since the last call, and bytes currently held */
SmallBlockCacheStats small_block_cache_take_stats();

#endif
