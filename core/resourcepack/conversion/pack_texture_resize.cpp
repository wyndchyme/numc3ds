#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_texture.h"
#include "pack_image.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

int pack_texture_fit_dimensions(u32 *width, u32 *height) {
    if (!*width || !*height || *width > PACK_IMAGE_DIMENSION_LIMIT || *height > PACK_IMAGE_DIMENSION_LIMIT ||
        *height > PACK_IMAGE_PIXEL_LIMIT / *width) {
        return 0;
    }
    u32 largest = *width > *height ? *width : *height;
    if (largest > PACK_TEXTURE_DIMENSION_LIMIT) {
        *width = (*width * PACK_TEXTURE_DIMENSION_LIMIT + largest / 2u) / largest;
        *height = (*height * PACK_TEXTURE_DIMENSION_LIMIT + largest / 2u) / largest;
        if (!*width) {
            *width = 1;
        }
        if (!*height) {
            *height = 1;
        }
    }
    return 1;
}

int pack_texture_fit_native(PackTexture *texture) {
    if (!texture || !texture->pixels) {
        return 0;
    }
    u32 width = texture->width;
    u32 height = texture->height;
    if (!pack_texture_fit_dimensions(&width, &height)) {
        return 0;
    }
    if (width == texture->width && height == texture->height) {
        return 1;
    }
    u8 *pixels = static_cast<u8 *>(s->host.heap_alloc(width * height * 4u));
    if (!pixels) {
        return 0;
    }
    /* sampling pixel centers keeps pixel-art colors and alpha unchanged */
    for (u32 y = 0; y < height; y++) {
        u32 source_y = (y * 2u + 1u) * texture->height / (height * 2u);
        for (u32 x = 0; x < width; x++) {
            u32 source_x = (x * 2u + 1u) * texture->width / (width * 2u);
            const u8 *source = texture->pixels + (source_y * texture->width + source_x) * 4u;
            u8 *destination = pixels + (y * width + x) * 4u;
            cp(destination, source, 4u);
        }
    }
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, diagnostic_pack_texture_resize_texture_resized(texture->width, texture->height, width, height));
    /* replace the buffer only after the complete scaled image exists */
    s->host.heap_free(texture->pixels);
    texture->pixels = pixels;
    texture->width = width;
    texture->height = height;
    return 1;
}
