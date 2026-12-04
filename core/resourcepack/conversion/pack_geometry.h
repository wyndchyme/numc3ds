#ifndef NUMC3DS_PACK_GEOMETRY_H
#define NUMC3DS_PACK_GEOMETRY_H

#include "pack_texture.h"

/* Tessellated-texture rectangle in source-image pixels; six signed words on disk */
struct PackGeometryRectangle {
    s32 x;
    s32 y;
    s32 width;
    s32 height;
    s32 reserved[2];
};

using PackGeometryEmitFn = int (*)(void *context, const PackGeometryRectangle *rectangle);

/* null emit measures demand; a zero callback result aborts generation */
int pack_geometry_generate(const PackTexture *texture, PackGeometryEmitFn emit, void *context, u32 *count);

#endif
