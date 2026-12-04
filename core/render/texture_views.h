#ifndef NUMC3DS_TEXTURE_VIEWS_H
#define NUMC3DS_TEXTURE_VIEWS_H

#include "../rt.h"

/* mce::TextureDescription, textures resolved through TexturePtr are read through the same width and height
   fields */
struct TextureDescriptionView {
    u32 (*const *vtable)(const void *);
    u32 width;
    u32 height;
    u8 format;
    u8 reserved0d[0x13];
    u32 mip_count;
};

static_assert(offsetof(TextureDescriptionView, width) == 0x4, "TextureDescriptionView.width");
static_assert(offsetof(TextureDescriptionView, height) == 0x8, "TextureDescriptionView.height");
static_assert(offsetof(TextureDescriptionView, format) == 0xC, "TextureDescriptionView.format");
static_assert(offsetof(TextureDescriptionView, mip_count) == 0x20, "TextureDescriptionView.mip_count");

/* slot 0 of the description vtable returns the byte size of the full mip chain */
enum { TEXTURE_DESCRIPTION_VTBL_BYTE_SIZE = 0 };

#endif
