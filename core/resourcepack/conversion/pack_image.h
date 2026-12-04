#ifndef NUMC3DS_PACK_IMAGE_H
#define NUMC3DS_PACK_IMAGE_H

#include "../../rt.h"

enum { PACK_IMAGE_DIMENSION_LIMIT = 32768, PACK_IMAGE_PIXEL_LIMIT = 8 * 1024 * 1024 / 4 };

int pack_image_file_dimensions(const char *path, u32 *width, u32 *height);

int pack_image_decode(const u8 *source, u32 length, u8 **pixels, u32 *width, u32 *height);

#endif
