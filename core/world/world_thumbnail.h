#ifndef NUMC3DS_WORLD_THUMBNAIL_H
#define NUMC3DS_WORLD_THUMBNAIL_H

#include "../rt.h"
#include "../util/texture_3dst_format.h"

enum {
    WT_THUMBNAIL_TEX_W = 256,
    WT_THUMBNAIL_TEX_H = 128,
    WT_THUMBNAIL_PIC_W = 160,
    WT_THUMBNAIL_PIC_H = 92,
};
constexpr size_t WT_THUMBNAIL_FILE_SIZE = sizeof(Texture3dstHeader) + WT_THUMBNAIL_TEX_W * WT_THUMBNAIL_TEX_H * 3;
constexpr int WT_THUMBNAIL_ROW_SIZE = WT_THUMBNAIL_TEX_W * 8 * 3;
constexpr int WT_THUMBNAIL_CACHE_SIZE = WT_THUMBNAIL_PIC_W * WT_THUMBNAIL_PIC_H * 3;

int wt_thumbnail_has_cache();
int wt_thumbnail_capture_active();
int wt_thumbnail_is_cached_world(const char *world_id);
void wt_thumbnail_invalidate_cache();
int wt_thumbnail_exists(const char *world_id);

int wt_thumbnail_install_ui_hooks();
void wt_thumbnail_remove_ui_hooks();
int wt_thumbnail_load_into_texture(void *texture, const char *world_id);

#endif
