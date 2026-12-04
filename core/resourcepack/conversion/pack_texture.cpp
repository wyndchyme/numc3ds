#include "../../util/texture_3dst_format.h"
#include "pack_texture.h"
#include "pack_image.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

static int valid_dimensions(u32 width, u32 height) {
    return width >= 4 && height >= 4 && width <= PACK_TEXTURE_DIMENSION_LIMIT &&
           height <= PACK_TEXTURE_DIMENSION_LIMIT && !(width & (width - 1)) && !(height & (height - 1));
}

static u32 tiled_index(u32 x, u32 y, u32 width, u32 height) {
    if (width < 8 || height < 8) {
        u32 tile_width = width < 8 ? width : 8;
        u32 tile_height = height < 8 ? height : 8;
        u32 morton = 0;
        u32 destination_bit = 0;
        for (u32 bit = 1; bit < tile_width || bit < tile_height; bit <<= 1) {
            if (bit < tile_width) {
                morton |= ((x & bit) != 0) << destination_bit++;
            }
            if (bit < tile_height) {
                morton |= ((y & bit) != 0) << destination_bit++;
            }
        }
        return (y / tile_height) * width * tile_height + (x / tile_width) * tile_width * tile_height + morton;
    }
    u32 morton = (x & 1u) | ((y & 1u) << 1) | ((x & 2u) << 1) | ((y & 2u) << 2) | ((x & 4u) << 2) | ((y & 4u) << 3);
    return (y & ~7u) * width + (x & ~7u) * 8u + morton;
}

int pack_texture_decode_image(const u8 *source, u32 length, PackTexture *texture) {
    if (!texture) {
        return 0;
    }
    zero(texture, sizeof(*texture));
    if (!pack_image_decode(source, length, &texture->pixels, &texture->width, &texture->height)) {
        return 0;
    }
    if (!pack_texture_fit_native(texture)) {
        pack_texture_release(texture);
        return 0;
    }
    return 1;
}

int pack_texture_decode_3dst(const u8 *source, u32 length, PackTexture *texture) {
    u32 bytes_per_pixel;
    if (!source || !texture || length < sizeof(Texture3dstHeader)) {
        return 0;
    }
    Texture3dstHeader header = texture_3dst_read_header(source);
    if (header.magic != TEXTURE_3DST_MAGIC || header.version != TEXTURE_3DST_VERSION) {
        return 0;
    }
    zero(texture, sizeof(*texture));
    u32 storage_width;
    storage_width = header.storage_width;
    u32 storage_height;
    storage_height = header.storage_height;
    u32 width;
    width = header.width;
    u32 height;
    height = header.height;
    u32 format;
    format = header.format & 255u;
    if (format == TEXTURE_3DST_RGBA8) {
        bytes_per_pixel = 4;
    } else if (format == TEXTURE_3DST_RGB8) {
        bytes_per_pixel = 3;
    } else {
        bytes_per_pixel = 2;
    }
    if (!valid_dimensions(storage_width, storage_height) || !width || !height || width > storage_width ||
        height > storage_height || format > TEXTURE_3DST_RGBA4 ||
        length - sizeof(Texture3dstHeader) < storage_width * storage_height * bytes_per_pixel) {
        return 0;
    }
    texture->pixels = static_cast<u8 *>(s->host.heap_alloc(width * height * 4u));
    if (!texture->pixels) {
        return 0;
    }
    texture->width = width;
    texture->height = height;
    if (format == TEXTURE_3DST_RGBA8 && storage_width >= 8 && storage_height >= 8) {
        static const u8 columns[8] = {0, 1, 4, 5, 16, 17, 20, 21};
        for (u32 y = 0; y < height; y++) {
            u32 gpu_y = storage_height - y - 1;
            u32 row = (gpu_y & ~7u) * storage_width + ((gpu_y & 1u) << 1) + ((gpu_y & 2u) << 2) + ((gpu_y & 4u) << 3);
            for (u32 x = 0; x < width; x++) {
                u32 pixel;
                __builtin_memcpy(&pixel,
                                 source + sizeof(Texture3dstHeader) + (row + (x & ~7u) * 8u + columns[x & 7u]) * 4u,
                                 sizeof(pixel));
                pixel = __builtin_bswap32(pixel);
                __builtin_memcpy(texture->pixels + (y * width + x) * 4u, &pixel, sizeof(pixel));
            }
        }
        return 1;
    }
    for (u32 y = 0; y < height; y++) {
        for (u32 x = 0; x < width; x++) {
            const u8 *pixel = source + sizeof(Texture3dstHeader) +
                              tiled_index(x, storage_height - y - 1, storage_width, storage_height) * bytes_per_pixel;
            u8 *output = texture->pixels + (y * width + x) * 4u;
            u32 packed = static_cast<u32>(pixel[0]) | (static_cast<u32>(pixel[1]) << 8);
            if (format == TEXTURE_3DST_RGBA8) {
                output[0] = pixel[3];
                output[1] = pixel[2];
                output[2] = pixel[1];
                output[3] = pixel[0];
            } else if (format == TEXTURE_3DST_RGB8) {
                output[0] = pixel[2];
                output[1] = pixel[1];
                output[2] = pixel[0];
                output[3] = 255;
            } else if (format == TEXTURE_3DST_RGBA4) {
                output[0] = ((packed >> 12) & 15u) * 17u;
                output[1] = ((packed >> 8) & 15u) * 17u;
                output[2] = ((packed >> 4) & 15u) * 17u;
                output[3] = (packed & 15u) * 17u;
            } else {
                u32 red = packed >> 11;
                u32 green = format == TEXTURE_3DST_RGBA5551 ? ((packed >> 6) & 31u) : ((packed >> 5) & 63u);
                u32 blue = format == TEXTURE_3DST_RGBA5551 ? ((packed >> 1) & 31u) : (packed & 31u);
                output[0] = (red << 3) | (red >> 2);
                output[1] =
                    format == TEXTURE_3DST_RGBA5551 ? ((green << 3) | (green >> 2)) : ((green << 2) | (green >> 4));
                output[2] = (blue << 3) | (blue >> 2);
                output[3] = format == TEXTURE_3DST_RGBA5551 && !(packed & 1u) ? 0 : 255;
            }
        }
    }
    return 1;
}

int pack_texture_write_3dst(const char *path, const PackTexture *texture) {
    if (!texture) {
        return 0;
    }
    PackTextureWriter *writer = pack_texture_writer_begin(path, texture->width, texture->height, 1);
    if (!writer) {
        return 0;
    }
    int success = pack_texture_writer_level(writer, texture) && pack_texture_writer_finish(writer);
    pack_texture_writer_close(writer);
    return success;
}

void pack_texture_release(PackTexture *texture) {
    if (texture && texture->pixels) {
        s->host.heap_free(texture->pixels);
        zero(texture, sizeof(*texture));
    }
}
