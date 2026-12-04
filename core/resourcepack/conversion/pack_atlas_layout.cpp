#include "pack_atlas.h"
#include "../../state.h"

struct AtlasSortEntry {
    u32 index;
    u32 width;
    u32 height;
    u32 area;
};

static u32 maximum(u32 first, u32 second) {
    return first > second ? first : second;
}

static int assign_positions(const PackAtlasTile *tiles, const AtlasSortEntry *order, u32 count, u32 padding,
                            u32 minimum_dimension, PackAtlasLayout *layout) {
    u32 x = padding;
    u32 y = padding;
    u32 row_height = 0;
    for (u32 i = 0; i < count; i++) {
        const AtlasSortEntry *entry = &order[i];
        const PackAtlasTile *tile = &tiles[entry->index];
        PackAtlasPlacement *placement = &layout->placements[entry->index];
        u32 height = entry->height < entry->width ? entry->height : entry->width;
        u32 actual_width = maximum(tile->width >> tile->half_resolution, minimum_dimension);
        u32 actual_height = maximum(tile->height >> tile->half_resolution, minimum_dimension);
        row_height = maximum(row_height, height + padding * 2u);
        if (x + entry->width + padding > layout->width || y + height + padding > layout->height) {
            return 0;
        }
        placement->x = x;
        placement->y = y;
        placement->width = actual_width;
        placement->height = actual_height < actual_width ? actual_height : actual_width;
        x += entry->width + padding * 2u;
        /* Bedrock tests the current tile width when deciding to start a new shelf */
        if (layout->width <= x + entry->width + padding) {
            y += row_height;
            x = padding;
            row_height = 0;
        }
    }
    return 1;
}

int pack_atlas_layout(const PackAtlasTile *tiles, u32 count, u32 padding, u32 minimum_tile_dimension,
                      PackAtlasLayout *layout) {
    u32 area = 0;
    int success = 0;
    if (!layout) {
        return 0;
    }
    zero(layout, sizeof(*layout));
    if (!tiles || !count || count > PACK_ATLAS_TILE_LIMIT || padding > 32 || !minimum_tile_dimension ||
        minimum_tile_dimension > PACK_ATLAS_DIMENSION_LIMIT) {
        return 0;
    }
    AtlasSortEntry *order;
    order = static_cast<AtlasSortEntry *>(s->host.heap_alloc(count * sizeof(*order)));
    layout->placements = static_cast<PackAtlasPlacement *>(s->host.heap_alloc(count * sizeof(*layout->placements)));
    if (!order || !layout->placements) {
        goto cleanup;
    }
    for (u32 i = 0; i < count; i++) {
        const PackAtlasTile *tile = &tiles[i];
        AtlasSortEntry entry;
        u32 position = i;
        if (!tile->width || !tile->height || tile->width > PACK_ATLAS_DIMENSION_LIMIT ||
            tile->height > PACK_ATLAS_DIMENSION_LIMIT || (tile->half_resolution != 0 && tile->half_resolution != 1)) {
            goto cleanup;
        }
        entry.index = i;
        u32 minimum_source_dimension = minimum_tile_dimension << tile->half_resolution;
        entry.width = maximum(tile->width, minimum_source_dimension);
        entry.height = maximum(tile->height, minimum_source_dimension);
        entry.area = entry.width * entry.height;
        u32 padded_area = (entry.width + padding * 2u) * (entry.height + padding * 2u);
        if (padded_area > PACK_ATLAS_LOGICAL_DIMENSION_LIMIT * PACK_ATLAS_LOGICAL_DIMENSION_LIMIT - area) {
            goto cleanup;
        }
        area += padded_area;
        /* stable ordering preserves the metadata order for equal-size tiles */
        while (position && order[position - 1].area > entry.area) {
            order[position] = order[position - 1];
            position--;
        }
        order[position] = entry;
    }
    layout->width = 1;
    layout->height = 1;
    for (;;) {
        if (layout->width * layout->height >= area &&
            assign_positions(tiles, order, count, padding, minimum_tile_dimension, layout)) {
            success = 1;
            break;
        }
        if (layout->width < layout->height && layout->width < PACK_ATLAS_LOGICAL_DIMENSION_LIMIT) {
            layout->width *= 2u;
        } else if (layout->height < PACK_ATLAS_LOGICAL_DIMENSION_LIMIT) {
            layout->height *= 2u;
        } else {
            break;
        }
    }
    layout->padding = padding;
    layout->tile_count = count;
    /* UV positions keep the logical atlas coordinates, the 3DS texture limit requires the same mip skipping used by
       Bedrock's memory budget */
    while ((layout->width >> layout->mip_skip) > PACK_ATLAS_DIMENSION_LIMIT ||
           (layout->height >> layout->mip_skip) > PACK_ATLAS_DIMENSION_LIMIT) {
        layout->mip_skip++;
    }
cleanup:
    if (order) {
        s->host.heap_free(order);
    }
    if (!success) {
        pack_atlas_layout_release(layout);
    }
    return success;
}

void pack_atlas_layout_release(PackAtlasLayout *layout) {
    if (layout) {
        if (layout->placements) {
            s->host.heap_free(layout->placements);
        }
        zero(layout, sizeof(*layout));
    }
}
