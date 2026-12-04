#include "pack_atlas.h"

static int valid_color(const float *color) {
    for (u32 channel = 0; channel < 4; channel++) {
        if (!(color[channel] >= 0.0f && color[channel] <= 1.0f)) {
            return 0;
        }
    }
    return 1;
}

static u32 source_coordinate(int coordinate, u32 source_size, u32 tile_size) {
    if (coordinate <= 0) {
        return 0;
    }
    u32 position = source_size == tile_size ? static_cast<u32>(coordinate)
                                            : static_cast<u32>(coordinate) * source_size / tile_size;
    return position < source_size ? position : source_size - 1u;
}

static void sample_pixel(float *result, const PackTexture *source, int x, int y, u32 scale, u32 tile_width,
                         u32 tile_height, float divisor) {
    u32 frame_height = source->height < source->width ? source->height : source->width;
    for (u32 channel = 0; channel < 4; channel++) {
        result[channel] = 0.0f;
    }
    for (u32 dy = 0; dy < scale; dy++) {
        u32 source_y = source_coordinate(y + static_cast<int>(dy), frame_height, tile_height);
        const u8 *row = source->pixels + source_y * source->width * 4u;
        for (u32 dx = 0; dx < scale; dx++) {
            int sample_x = x + static_cast<int>(dx);
            u32 source_x = source_coordinate(sample_x, source->width, tile_width);
            const u8 *pixel = row + source_x * 4u;
            for (u32 channel = 0; channel < 4; channel++) {
                result[channel] += pixel[channel] * divisor;
            }
        }
    }
}

static void sample_unmodified(u8 *output, const PackTexture *source, int x, int y, u32 scale, u32 tile_width,
                              u32 tile_height, u32 mip_level) {
    u32 sum[4] = {};
    u32 frame_height = source->height < source->width ? source->height : source->width;
    for (u32 dy = 0; dy < scale; dy++) {
        u32 source_y = source_coordinate(y + static_cast<int>(dy), frame_height, tile_height);
        const u8 *row = source->pixels + source_y * source->width * 4u;
        for (u32 dx = 0; dx < scale; dx++) {
            const u8 *pixel = row + source_coordinate(x + static_cast<int>(dx), source->width, tile_width) * 4u;
            for (u32 channel = 0; channel < 4; channel++) {
                sum[channel] += pixel[channel];
            }
        }
    }
    for (u32 channel = 0; channel < 4; channel++) {
        output[channel] = sum[channel] >> (mip_level * 2u);
    }
}

int pack_atlas_render_tile(PackTexture *atlas, const PackTexture *source, const PackAtlasTile *tile,
                           const PackAtlasPlacement *placement, u32 padding, u32 mip_level) {
    if (!atlas || !atlas->pixels || !source || !source->pixels || !tile || !placement || !atlas->width ||
        !atlas->height || atlas->width > PACK_ATLAS_DIMENSION_LIMIT || atlas->height > PACK_ATLAS_DIMENSION_LIMIT ||
        !source->width || !source->height || source->width > PACK_ATLAS_DIMENSION_LIMIT ||
        source->height > PACK_ATLAS_DIMENSION_LIMIT || source->width != tile->width || source->height != tile->height ||
        mip_level > 12 || padding > 32 || (tile->half_resolution != 0 && tile->half_resolution != 1) ||
        !valid_color(tile->tint_color) || !valid_color(tile->overlay_color) || !valid_color(tile->mip_fade_color) ||
        !(tile->mip_fade_amount >= 0.0f && tile->mip_fade_amount <= 1.0f)) {
        return 0;
    }
    u32 scale = 1u << mip_level;
    float divisor = 1.0f / (255.0f * scale * scale);
    u32 tile_width = placement->width << tile->half_resolution;
    if (tile_width < source->width) {
        tile_width = source->width;
    }
    u32 tile_height = source->height < source->width ? source->height : source->width;
    if (tile_height < (placement->height << tile->half_resolution)) {
        tile_height = placement->height << tile->half_resolution;
    }
    if (!tile_width || !tile_height || tile_width > PACK_ATLAS_DIMENSION_LIMIT ||
        tile_height > PACK_ATLAS_DIMENSION_LIMIT || placement->x < padding || placement->y < padding) {
        return 0;
    }
    u32 start_x = (placement->x - padding) / scale;
    u32 start_y = (placement->y - padding) / scale;
    u32 end_x = (placement->x + tile_width + padding) / scale;
    u32 end_y = (placement->y + tile_height + padding) / scale;
    if (end_x > atlas->width || end_y > atlas->height) {
        return 0;
    }
    int unmodified = tile->overlay_color[3] == 0.0f && tile->mip_fade_amount == 0.0f;
    for (u32 channel = 0; channel < 3; channel++) {
        unmodified &= tile->tint_color[channel] == 1.0f;
    }
    for (u32 y = start_y; y < end_y; y++) {
        for (u32 x = start_x; x < end_x; x++) {
            float color[4];
            u8 *output = atlas->pixels + (y * atlas->width + x) * 4u;
            if (unmodified) {
                sample_unmodified(output, source, static_cast<int>(x * scale) - static_cast<int>(placement->x),
                                  static_cast<int>(y * scale) - static_cast<int>(placement->y), scale, tile_width,
                                  tile_height, mip_level);
                continue;
            }
            sample_pixel(color, source, static_cast<int>(x * scale) - static_cast<int>(placement->x),
                         static_cast<int>(y * scale) - static_cast<int>(placement->y), scale, tile_width, tile_height,
                         divisor);
            float alpha_weight = color[3] * tile->overlay_color[3];
            for (u32 channel = 0; channel < 3; channel++) {
                color[channel] *= tile->tint_color[channel];
                color[channel] += (color[channel] * tile->overlay_color[channel] - color[channel]) * alpha_weight;
            }
            if (tile->overlay_color[3] > 0.0f) {
                color[3] = 1.0f;
            }
            for (u32 channel = 0; channel < 4; channel++) {
                color[channel] = color[channel] * (1.0f - tile->mip_fade_amount) +
                                 tile->mip_fade_color[channel] * tile->mip_fade_amount;
                output[channel] = static_cast<u8>(color[channel] * 255.0f);
            }
        }
    }
    return 1;
}
