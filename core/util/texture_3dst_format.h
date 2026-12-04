#ifndef NUMC3DS_TEXTURE_3DST_FORMAT_H
#define NUMC3DS_TEXTURE_3DST_FORMAT_H

#include "../rt.h"

enum { TEXTURE_3DST_MAGIC = 0x54534433u, TEXTURE_3DST_VERSION = 3 };

enum Texture3dstFormat {
    TEXTURE_3DST_RGBA8,
    TEXTURE_3DST_RGB8,
    TEXTURE_3DST_RGBA5551,
    TEXTURE_3DST_RGB565,
    TEXTURE_3DST_RGBA4
};

struct Texture3dstHeader {
    u32 magic;
    u32 version;
    u32 format;
    u32 storage_width;
    u32 storage_height;
    u32 width;
    u32 height;
    u32 mip_count;
};

static_assert(sizeof(Texture3dstHeader) == 32, "3DST header size");
static_assert(offsetof(Texture3dstHeader, storage_width) == 12, "3DST storage dimensions");
static_assert(offsetof(Texture3dstHeader, width) == 20, "3DST image dimensions");
static_assert(offsetof(Texture3dstHeader, mip_count) == 28, "3DST mip count");

static inline u32 texture_3dst_read_word(const u8 *bytes) {
    return static_cast<u32>(bytes[0]) | (static_cast<u32>(bytes[1]) << 8) | (static_cast<u32>(bytes[2]) << 16) |
           (static_cast<u32>(bytes[3]) << 24);
}

static inline Texture3dstHeader texture_3dst_read_header(const u8 *bytes) {
    Texture3dstHeader header;
    header.magic = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, magic));
    header.version = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, version));
    header.format = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, format));
    header.storage_width = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, storage_width));
    header.storage_height = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, storage_height));
    header.width = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, width));
    header.height = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, height));
    header.mip_count = texture_3dst_read_word(bytes + offsetof(Texture3dstHeader, mip_count));
    return header;
}

#endif
