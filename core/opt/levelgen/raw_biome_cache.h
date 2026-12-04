#ifndef NUMC3DS_RAW_BIOME_CACHE_H
#define NUMC3DS_RAW_BIOME_CACHE_H

enum { RAW_BIOME_WINDOW = 10 };

/* fills biomes[RAW_BIOME_WINDOW * RAW_BIOME_WINDOW] (x fastest) with the raw 1:4 biomes of the window at (x, z),
   as the biome source's own fill (vtable slot 3) produces them. source is the calling thread's biome source */
void raw_biome_cache_fill(void *source, void **biomes, int x, int z);

/* Serves the voronoi layer's 1:4 parent requests from the same tiles */
int raw_biome_cache_install();

#endif
