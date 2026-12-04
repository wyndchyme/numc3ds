#ifndef NUMC3DS_MAP_PREVIEW_TEXTURE_H
#define NUMC3DS_MAP_PREVIEW_TEXTURE_H
#include "rt.h"
struct MapPreviewTexture {
    u32 saved[8];
    void *sprite;
};
int map_preview_texture_begin(MapPreviewTexture *binding, void *game, void *sprite, void *data);
void map_preview_texture_end(MapPreviewTexture *binding);
void map_preview_texture_reset();
void map_preview_texture_dirty(void *data);
#endif
