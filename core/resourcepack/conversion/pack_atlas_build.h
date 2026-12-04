#ifndef NUMC3DS_PACK_ATLAS_BUILD_H
#define NUMC3DS_PACK_ATLAS_BUILD_H

#include "pack_atlas.h"

struct PackAtlasBuild;
using PackAtlasLoadFn = int (*)(void *context, u32 source_index, PackTexture *texture);

struct PackAtlasDescription {
    const PackAtlasTile *tiles;
    u32 tile_count;
    const PackAtlasSet *sets;
    u32 set_count;
    const PackAtlasCoordinate *coordinates;
    u32 coordinate_count;
    u32 padding;
    u32 minimum_tile_dimension;
    u32 mip_count;
};

/* description arrays and loader context must remain alive until close, the loader returns a new image, which the
   build frees after all its mips */
PackAtlasBuild *pack_atlas_build_begin(const char *texture_path, const char *uv_path,
                                       const PackAtlasDescription *description, PackAtlasLoadFn load, void *context);
/* one tile or output level per step, returns 0 while pending, 1 when complete, -1 on failure */
int pack_atlas_build_step(PackAtlasBuild *build);
u32 pack_atlas_build_mip_count(const PackAtlasBuild *build);
void pack_atlas_build_close(PackAtlasBuild *build);

#endif
