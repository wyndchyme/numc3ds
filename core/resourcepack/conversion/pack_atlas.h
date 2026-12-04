#ifndef NUMC3DS_PACK_ATLAS_H
#define NUMC3DS_PACK_ATLAS_H

#include "pack_texture.h"

enum { PACK_ATLAS_TILE_LIMIT = 16384, PACK_ATLAS_DIMENSION_LIMIT = 1024, PACK_ATLAS_LOGICAL_DIMENSION_LIMIT = 32768 };

struct PackAtlasTile {
    u32 source_index;
    u32 width;
    u32 height;
    int half_resolution;
    float tint_color[4];
    float overlay_color[4];
    float mip_fade_color[4];
    float mip_fade_amount;
};

struct PackAtlasPlacement {
    u32 x;
    u32 y;
    u32 width;
    u32 height;
};

struct PackAtlasLayout {
    u32 width;
    u32 height;
    u32 padding;
    u32 tile_count;
    u32 mip_skip;
    PackAtlasPlacement *placements;
};

/* the layout holds the placements, tiles remain in declaration order */
int pack_atlas_layout(const PackAtlasTile *tiles, u32 count, u32 padding, u32 minimum_tile_dimension,
                      PackAtlasLayout *layout);
void pack_atlas_layout_release(PackAtlasLayout *layout);
int pack_atlas_render_tile(PackTexture *atlas, const PackTexture *source, const PackAtlasTile *tile,
                           const PackAtlasPlacement *placement, u32 padding, u32 mip_level);

struct PackAtlasSet {
    u32 hash;
    u32 coordinate_count;
    u32 first_coordinate;
};

struct PackAtlasCoordinate {
    const char *name;
    u32 tile_index;
    u8 page;
};

/* the native UV loader uses offsets on disk and patches them to pointers */
int pack_atlas_write_uvs(const char *path, const PackAtlasLayout *layout, const PackAtlasSet *sets, u32 set_count,
                         const PackAtlasCoordinate *coordinates, u32 coordinate_count);

#endif
