#include "../util/texture_3dst_format.h"
#include "skin_texture_decode.h"
#include "../state.h"

static u8 expand_five_bits(u32 value) {
    return static_cast<u8>((value << 3) | (value >> 2));
}

static u32 tiled_pixel_index(u32 x, u32 y, u32 width) {
    u32 morton = (x & 1u) | ((y & 1u) << 1) | ((x & 2u) << 1) | ((y & 2u) << 2) | ((x & 4u) << 2) | ((y & 4u) << 3);
    return (y & ~7u) * width + (x & ~7u) * 8u + morton;
}

static void decode_pixel(const u8 *source, u32 format, u8 *destination) {
    if (format == TEXTURE_3DST_RGBA8) {
        destination[0] = source[3];
        destination[1] = source[2];
        destination[2] = source[1];
        destination[3] = source[0];
        return;
    }
    if (format == TEXTURE_3DST_RGB8) {
        destination[0] = source[2];
        destination[1] = source[1];
        destination[2] = source[0];
        destination[3] = 255u;
        return;
    }
    u32 packed = static_cast<u32>(source[0]) | (static_cast<u32>(source[1]) << 8);
    if (format == TEXTURE_3DST_RGBA5551) {
        destination[0] = expand_five_bits((packed >> 11) & 31u);
        destination[1] = expand_five_bits((packed >> 6) & 31u);
        destination[2] = expand_five_bits((packed >> 1) & 31u);
        destination[3] = (packed & 1u) ? 255u : 0u;
    } else if (format == TEXTURE_3DST_RGB565) {
        u32 green = (packed >> 5) & 63u;
        destination[0] = expand_five_bits((packed >> 11) & 31u);
        destination[1] = static_cast<u8>((green << 2) | (green >> 4));
        destination[2] = expand_five_bits(packed & 31u);
        destination[3] = 255u;
    } else {
        destination[0] = static_cast<u8>(((packed >> 12) & 15u) * 17u);
        destination[1] = static_cast<u8>(((packed >> 8) & 15u) * 17u);
        destination[2] = static_cast<u8>(((packed >> 4) & 15u) * 17u);
        destination[3] = static_cast<u8>((packed & 15u) * 17u);
    }
}

int skin_texture_decode(const u8 *source, u32 source_length, u8 **pixels_out, u32 *length_out) {
    u32 bytes_per_pixel;

    if (!source || source_length < sizeof(Texture3dstHeader) || !pixels_out || !length_out || !s ||
        !s->host.heap_alloc) {
        return 0;
    }
    *pixels_out = nullptr;
    *length_out = 0;
    Texture3dstHeader header = texture_3dst_read_header(source);
    if (header.magic != TEXTURE_3DST_MAGIC || header.version != TEXTURE_3DST_VERSION) {
        return 0;
    }
    u32 format;
    format = header.format & 255u;
    u32 width = header.storage_width;
    u32 height = header.storage_height;
    if (format > TEXTURE_3DST_RGBA4 || width != 64u || (height != 32u && height != 64u)) {
        return 0;
    }
    if (format == TEXTURE_3DST_RGBA8) {
        bytes_per_pixel = 4;
    } else if (format == TEXTURE_3DST_RGB8) {
        bytes_per_pixel = 3;
    } else {
        bytes_per_pixel = 2;
    }
    if (source_length < sizeof(Texture3dstHeader) + width * height * bytes_per_pixel) {
        return 0;
    }
    u32 length = width * height * 4u;
    u8 *pixels = static_cast<u8 *>(s->host.heap_alloc(length));
    if (!pixels) {
        return 0;
    }
    for (u32 y = 0; y < height; y++) {
        u32 gpu_y = height - 1u - y;
        for (u32 x = 0; x < width; x++) {
            u32 index = tiled_pixel_index(x, gpu_y, width);
            decode_pixel(source + sizeof(Texture3dstHeader) + index * bytes_per_pixel, format,
                         pixels + (y * width + x) * 4u);
        }
    }
    *pixels_out = pixels;
    *length_out = length;
    return 1;
}
