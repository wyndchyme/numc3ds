#ifndef NUMC3DS_PACK_GEOMETRY_MERGE_H
#define NUMC3DS_PACK_GEOMETRY_MERGE_H

#include "pack_stack_atlas.h"

struct PackGeometryLayer {
    PackAssetLayer assets;
    const char *path;
};

struct PackGeometryMerge;

/* layers, their path strings, and reader contexts remain borrowed until close
   a higher-priority entry replaces the entire lower-priority shape */
PackGeometryMerge *pack_geometry_merge_begin(const char *output, const PackGeometryLayer *layers, u32 count);
int pack_geometry_merge_step(PackGeometryMerge *merge);
void pack_geometry_merge_close(PackGeometryMerge *merge);

#endif
