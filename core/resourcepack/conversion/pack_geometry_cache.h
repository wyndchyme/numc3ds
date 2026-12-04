#ifndef NUMC3DS_PACK_GEOMETRY_CACHE_H
#define NUMC3DS_PACK_GEOMETRY_CACHE_H

#include "pack_geometry.h"

struct PackGeometryCache;
/* the loader returns a new image, freed after each measurement or write, source indices refer to the caller's order,
   even though the file is sorted */
using PackGeometryLoadFn = int (*)(void *context, u32 source_index, PackTexture *texture);

/* write into a new staging directory, the caller publishes its ready marker
   after this job and the corresponding atlases both finish */
PackGeometryCache *pack_geometry_cache_begin(const char *path, const u32 *hashes, u32 count, PackGeometryLoadFn load,
                                             void *context);
int pack_geometry_cache_step(PackGeometryCache *cache);
/* Feed an already decoded source before stepping, ownership stays with caller */
int pack_geometry_cache_measure_texture(PackGeometryCache *cache, u32 source_index, const PackTexture *texture);
void pack_geometry_cache_close(PackGeometryCache *cache);

#endif
