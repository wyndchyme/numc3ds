#ifndef NUMC3DS_PACK_TEXTURE_H
#define NUMC3DS_PACK_TEXTURE_H

#include "../../rt.h"

enum { PACK_TEXTURE_DIMENSION_LIMIT = 1024 };

struct PackTexture {
    u8 *pixels;
    u32 width;
    u32 height;
};

int pack_texture_decode_image(const u8 *source, u32 length, PackTexture *texture);
/* fit decoded images to native upload limits, preserving their aspect ratio */
int pack_texture_fit_dimensions(u32 *width, u32 *height);
u32 pack_texture_storage_dimension(u32 logical);
int pack_texture_fit_native(PackTexture *texture);
int pack_texture_decode_3dst(const u8 *source, u32 length, PackTexture *texture);
int pack_texture_write_3dst(const char *path, const PackTexture *texture);
struct PackTextureWriter;

PackTextureWriter *pack_texture_writer_begin(const char *path, u32 width, u32 height, u32 mip_count);
int pack_texture_writer_level(PackTextureWriter *writer, const PackTexture *texture);
int pack_texture_writer_finish(PackTextureWriter *writer);
void pack_texture_writer_close(PackTextureWriter *writer);
void pack_texture_release(PackTexture *texture);

#endif
