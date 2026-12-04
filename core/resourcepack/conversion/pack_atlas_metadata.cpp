#include "pack_atlas_metadata.h"
#include "../resource_pack_discovery.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../util/native_json.h"

struct PackAtlasMetadata {
    PackAtlasDescription description;
    PackAtlasTile *tiles;
    PackAtlasSet *sets;
    PackAtlasCoordinate *coordinates;
    char *names;
    u32 name_bytes;
    u32 next_name;
    u32 next_set;
    u32 next_coordinate;
    PackAtlasResolveFn resolve;
    void *context;
};

static int is_null(void *value) {
    return !value || native_json_value_is_null(value);
}

static int is_array(void *value) {
    return !is_null(value) && native_json_value_is_array_or_null(value);
}

static int unsigned_member(void *object, const char *name, u32 fallback, u32 maximum, u32 *output) {
    void *value = pack_json_member(object, name);
    if (is_null(value)) {
        *output = fallback;
        return 1;
    }
    if (!native_json_value_is_int(value) && !native_json_value_is_uint(value)) {
        return 0;
    }
    s64 number = native_json_value_as_int64(value);
    if (number < 0 || number > maximum) {
        return 0;
    }
    *output = static_cast<u32>(number);
    return 1;
}

static int number_member(void *object, const char *name, float fallback, float *output) {
    void *value = pack_json_member(object, name);
    if (is_null(value)) {
        *output = fallback;
        return 1;
    }
    if (!native_json_value_is_double(value) && !native_json_value_is_int(value) && !native_json_value_is_uint(value)) {
        return 0;
    }
    double number = native_json_value_as_double(value);
    if (!(number >= 0.0 && number <= 8.0)) {
        return 0;
    }
    *output = static_cast<float>(number);
    return 1;
}

static int hexadecimal_digit(char digit) {
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    if (digit >= 'a' && digit <= 'f') {
        return digit - 'a' + 10;
    }
    if (digit >= 'A' && digit <= 'F') {
        return digit - 'A' + 10;
    }
    return -1;
}

static int parse_color(void *value, float *color) {
    u32 packed = 0;
    if (is_null(value)) {
        return 1;
    }
    if (is_array(value)) {
        u32 count = pack_json_size(value);
        if (count < 3 || count > 4) {
            return 0;
        }
        for (u32 channel = 0; channel < 4; channel++) {
            s64 component = 255;
            if (channel < count) {
                void *part = pack_json_index(value, channel);
                if (!native_json_value_is_int(part) && !native_json_value_is_uint(part)) {
                    return 0;
                }
                component = native_json_value_as_int64(part);
            }
            if (component < 0) {
                component = 0;
            }
            if (component > 255) {
                component = 255;
            }
            color[channel] = static_cast<float>(component) / 255.0f;
        }
        return 1;
    }
    const char *text = pack_json_string(value);
    if (!text || text[0] != '#') {
        return 0;
    }
    u32 length = text_len(text);
    if (length != 7 && length != 9) {
        return 0;
    }
    for (u32 i = 1; i < length; i++) {
        int digit = hexadecimal_digit(text[i]);
        if (digit < 0) {
            return 0;
        }
        packed = (packed << 4) | static_cast<u32>(digit);
    }
    color[0] = static_cast<float>((packed >> 16) & 255u) / 255.0f;
    color[1] = static_cast<float>((packed >> 8) & 255u) / 255.0f;
    color[2] = static_cast<float>(packed & 255u) / 255.0f;
    color[3] = static_cast<float>(packed >> 24) / 255.0f;
    return 1;
}

static const char *element_path(void *element) {
    const char *path = pack_json_string(element);
    if (!path) {
        path = pack_json_string(pack_json_member(element, "path"));
    }
    return path;
}

struct AtlasPathVisitor {
    PackAtlasPathFn visit;
    void *context;
};

static int visit_node_paths(void *context, const char *, void *node) {
    AtlasPathVisitor *visitor = static_cast<AtlasPathVisitor *>(context);
    void *textures = pack_json_member(node, "textures");
    u32 count = is_array(textures) ? pack_json_size(textures) : 1;
    if (!count || count > PACK_ATLAS_TILE_LIMIT) {
        return 0;
    }
    for (u32 index = 0; index < count; index++) {
        void *element = is_array(textures) ? pack_json_index(textures, index) : textures;
        const char *path = element_path(element);
        if (!path || !wt_fs_validate_relative(path) || !visitor->visit(visitor->context, path)) {
            return 0;
        }
    }
    return 1;
}

int pack_atlas_metadata_visit_paths(void *root, PackAtlasPathFn visit, void *context) {
    AtlasPathVisitor visitor = {visit, context};
    void *data = pack_json_member(root, "texture_data");
    return visit && data && pack_json_visit(data, visit_node_paths, &visitor);
}

static int count_node(void *context, const char *name, void *node) {
    PackAtlasMetadata *metadata = static_cast<PackAtlasMetadata *>(context);
    void *textures = pack_json_member(node, "textures");
    u32 count = is_array(textures) ? pack_json_size(textures) : 1;
    if (!name || !name[0] || !count || count > PACK_ATLAS_TILE_LIMIT - metadata->description.coordinate_count ||
        metadata->description.set_count >= PACK_ATLAS_TILE_LIMIT) {
        return 0;
    }
    for (u32 index = 0; index < count; index++) {
        const char *path = element_path(is_array(textures) ? pack_json_index(textures, index) : textures);
        if (!path || !wt_fs_validate_relative(path)) {
            return 0;
        }
        u32 length = text_len(path);
        if (!length || length >= WT_FS_MAX_PATH) {
            return 0;
        }
        metadata->name_bytes += length + 1u;
    }
    metadata->description.coordinate_count += count;
    metadata->description.set_count++;
    return 1;
}

static int equal_tile(const PackAtlasTile *first, const PackAtlasTile *second) {
    if (first->source_index != second->source_index || first->width != second->width ||
        first->height != second->height || first->half_resolution != second->half_resolution ||
        first->mip_fade_amount != second->mip_fade_amount) {
        return 0;
    }
    for (u32 channel = 0; channel < 4; channel++) {
        if (first->tint_color[channel] != second->tint_color[channel] ||
            first->overlay_color[channel] != second->overlay_color[channel] ||
            first->mip_fade_color[channel] != second->mip_fade_color[channel]) {
            return 0;
        }
    }
    return 1;
}

static int read_element(PackAtlasMetadata *metadata, void *element, int quad, float node_fade,
                        const float *node_fade_color, PackAtlasTile *tile) {
    const char *path = element_path(element);
    zero(tile, sizeof(*tile));
    tile->half_resolution = quad;
    for (u32 channel = 0; channel < 4; channel++) {
        tile->tint_color[channel] = 1.0f;
        tile->mip_fade_color[channel] = node_fade_color[channel];
    }
    tile->mip_fade_amount = node_fade;
    if (!pack_json_string(element)) {
        if (!number_member(element, "mip_fade_amount", 0.0f, &tile->mip_fade_amount) ||
            !parse_color(pack_json_member(element, "mip_fade_color"), tile->mip_fade_color) ||
            !parse_color(pack_json_member(element, "tint_color"), tile->tint_color)) {
            return 0;
        }
        const char *overlay = pack_json_string(pack_json_member(element, "overlay_color"));
        if (overlay) {
            if (!parse_color(pack_json_member(element, "overlay_color"), tile->overlay_color)) {
                return 0;
            }
            tile->overlay_color[3] = 1.0f;
        }
    }
    tile->mip_fade_amount /= metadata->description.mip_count;
    if (tile->mip_fade_amount > 1.0f || !path) {
        return 0;
    }
    return metadata->resolve(metadata->context, path, &tile->source_index, &tile->width, &tile->height);
}

static int read_node(void *context, const char *name, void *node) {
    PackAtlasMetadata *metadata = static_cast<PackAtlasMetadata *>(context);
    void *textures = pack_json_member(node, "textures");
    void *quad_value = pack_json_member(node, "quad");
    u32 count = is_array(textures) ? pack_json_size(textures) : 1;
    PackAtlasSet *set = &metadata->sets[metadata->next_set];
    float fade_color[4] = {};
    int quad = 0;
    if (!is_null(quad_value)) {
        if (!native_json_value_is_bool(quad_value) && !native_json_value_is_int(quad_value) &&
            !native_json_value_is_uint(quad_value)) {
            return 0;
        }
        quad = native_json_value_as_bool(quad_value, 0);
    }
    float fade;
    if (!number_member(node, "mip_fade_amount", 0.0f, &fade) ||
        !parse_color(pack_json_member(node, "mip_fade_color"), fade_color)) {
        return 0;
    }
    set->hash = resource_pack_joaat_hash(name);
    set->first_coordinate = metadata->next_coordinate;
    set->coordinate_count = count;
    for (u32 index = 0; index < count; index++) {
        void *element = is_array(textures) ? pack_json_index(textures, index) : textures;
        PackAtlasCoordinate *coordinate = &metadata->coordinates[metadata->next_coordinate];
        PackAtlasTile tile;
        const char *path = element_path(element);
        u32 tile_index = 0;
        u32 length = text_len(path) + 1u;
        if (!read_element(metadata, element, quad, fade, fade_color, &tile)) {
            return 0;
        }
        while (tile_index < metadata->description.tile_count && !equal_tile(&metadata->tiles[tile_index], &tile)) {
            tile_index++;
        }
        if (tile_index == metadata->description.tile_count) {
            metadata->tiles[tile_index] = tile;
            metadata->description.tile_count++;
        }
        cp(metadata->names + metadata->next_name, path, length);
        coordinate->name = metadata->names + metadata->next_name;
        coordinate->tile_index = tile_index;
        coordinate->page = 0;
        metadata->next_name += length;
        metadata->next_coordinate++;
    }
    metadata->next_set++;
    return 1;
}

PackAtlasMetadata *pack_atlas_metadata_create(void *root, PackAtlasResolveFn resolve, void *context) {
    void *data = pack_json_member(root, "texture_data");
    if (!root || !resolve || is_null(data)) {
        return nullptr;
    }
    PackAtlasMetadata *metadata;
    metadata = static_cast<PackAtlasMetadata *>(s->host.heap_alloc(sizeof(*metadata)));
    if (!metadata) {
        return nullptr;
    }
    zero(metadata, sizeof(*metadata));
    metadata->resolve = resolve;
    metadata->context = context;
    metadata->description.minimum_tile_dimension = 16;
    if (!unsigned_member(root, "padding", 0, 32, &metadata->description.padding) ||
        !unsigned_member(root, "num_mip_levels", 1, 8, &metadata->description.mip_count) ||
        !metadata->description.mip_count || !pack_json_visit(data, count_node, metadata) ||
        !metadata->description.set_count || !metadata->description.coordinate_count) {
        goto failure;
    }
    metadata->tiles = static_cast<PackAtlasTile *>(
        s->host.heap_alloc(metadata->description.coordinate_count * sizeof(*metadata->tiles)));
    metadata->sets =
        static_cast<PackAtlasSet *>(s->host.heap_alloc(metadata->description.set_count * sizeof(*metadata->sets)));
    metadata->coordinates = static_cast<PackAtlasCoordinate *>(
        s->host.heap_alloc(metadata->description.coordinate_count * sizeof(*metadata->coordinates)));
    metadata->names = static_cast<char *>(s->host.heap_alloc(metadata->name_bytes));
    if (!metadata->tiles || !metadata->sets || !metadata->coordinates || !metadata->names ||
        !pack_json_visit(data, read_node, metadata)) {
        goto failure;
    }
    metadata->description.tiles = metadata->tiles;
    metadata->description.sets = metadata->sets;
    metadata->description.coordinates = metadata->coordinates;
    return metadata;
failure:
    pack_atlas_metadata_close(metadata);
    return nullptr;
}

const PackAtlasDescription *pack_atlas_metadata_description(const PackAtlasMetadata *metadata) {
    return metadata ? &metadata->description : nullptr;
}

void pack_atlas_metadata_close(PackAtlasMetadata *metadata) {
    if (metadata) {
        if (metadata->tiles) {
            s->host.heap_free(metadata->tiles);
        }
        if (metadata->sets) {
            s->host.heap_free(metadata->sets);
        }
        if (metadata->coordinates) {
            s->host.heap_free(metadata->coordinates);
        }
        if (metadata->names) {
            s->host.heap_free(metadata->names);
        }
        s->host.heap_free(metadata);
    }
}
