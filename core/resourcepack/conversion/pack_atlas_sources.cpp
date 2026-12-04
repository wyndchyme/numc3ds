#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_atlas_sources.h"
#include "../pack_work.h"
#include "../server_pack_resources.h"
#include "pack_input_reader.h"
#include "pack_asset_fingerprint.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { SOURCE_BYTES_LIMIT = 8 * 1024 * 1024, DECODED_BYTES_LIMIT = 2 * 1024 * 1024 };
struct AtlasSource {
    AtlasSource *next;
    u32 index, layer, width, height;
    PackTexture decoded;
    char path[];
};

struct PackAtlasSources {
    const PackAssetLayer *layers;
    u32 layer_count, count, decoded_bytes;
    AtlasSource *head;
    NativeInput *inputs;
};

static int texture_path(const char *path, char *output) {
    u32 length = text_len(path);
    if (!wt_fs_validate_relative(path)) {
        return 0;
    }
    if (length > 4 && (streq(path + length - 4, ".png") || streq(path + length - 4, ".tga"))) {
        length -= 4;
    } else if (length > 5 && streq(path + length - 5, ".3dst")) {
        length -= 5;
    }
    if (!length || length + 6 > WT_FS_MAX_PATH) {
        return 0;
    }
    cp(output, path, length);
    cp(output + length, ".3dst", 6);
    return 1;
}

static AtlasSource *find_source(PackAtlasSources *sources, const char *path) {
    for (AtlasSource *source = sources->head; source; source = source->next) {
        if (streq(source->path, path)) {
            return source;
        }
    }
    return nullptr;
}

static int read_source(const PackAssetLayer *layer, const char *path, PackTexture *decoded) {
    u8 *bytes = nullptr;
    u32 length = 0;
    int result = layer->read(layer->context, path, &bytes, &length);
    if (result == 1) {
        result = bytes && length && length <= SOURCE_BYTES_LIMIT && pack_texture_decode_3dst(bytes, length, decoded)
                     ? 1
                     : -1;
    }
    if (bytes) {
        s->host.heap_free(bytes);
    }
    return result;
}

static AtlasSource *add_source(PackAtlasSources *sources, const char *path, u32 layer) {
    if (sources->count == PACK_ATLAS_TILE_LIMIT) {
        return nullptr;
    }
    AtlasSource *source = static_cast<AtlasSource *>(s->host.heap_alloc(sizeof(*source) + text_len(path) + 1));
    if (!source) {
        return nullptr;
    }
    zero(source, sizeof(*source));
    source->index = sources->count++;
    source->layer = layer;
    cp(source->path, path, text_len(path) + 1);
    source->next = sources->head;
    sources->head = source;
    return source;
}

static void retain_decoded(PackAtlasSources *sources, AtlasSource *source, PackTexture *decoded) {
    source->width = decoded->width;
    source->height = decoded->height;
    u32 bytes = source->width * source->height * 4;
    if (bytes <= DECODED_BYTES_LIMIT - sources->decoded_bytes) {
        source->decoded = *decoded;
        zero(decoded, sizeof(*decoded));
        sources->decoded_bytes += bytes;
    }
}

struct AtlasInput {
    PackAtlasSources *sources;
    u8 *bytes;
    u32 used;
};
static int input_begin(void *context, const NativeInput *input) {
    AtlasInput *reader = static_cast<AtlasInput *>(context);
    reader->used = 0;
    reader->bytes = static_cast<u8 *>(s->host.heap_alloc(input->bytes));
    return reader->bytes != nullptr;
}
static int input_data(void *context, const NativeInput *input, const void *bytes, u32 size) {
    AtlasInput *reader = static_cast<AtlasInput *>(context);
    if (size > input->bytes - reader->used) {
        return 0;
    }
    cp(reader->bytes + reader->used, bytes, size);
    reader->used += size;
    return 1;
}
static int input_end(void *context, const NativeInput *input) {
    AtlasInput *reader = static_cast<AtlasInput *>(context);
    PackTexture decoded = {};
    AtlasSource *source = reader->sources->head;
    while (source && source->index != static_cast<u32>(input->texture)) {
        source = source->next;
    }
    int valid =
        source && reader->used == input->bytes && pack_texture_decode_3dst(reader->bytes, input->bytes, &decoded);
    if (valid) {
        retain_decoded(reader->sources, source, &decoded);
    }
    pack_texture_release(&decoded);
    s->host.heap_free(reader->bytes);
    reader->bytes = nullptr;
    return valid;
}

static int resolve_input(void *context, const NativeInput *input, char *path, u32 capacity, u32 *bytes,
                         PackInputFile *file) {
    AtlasInput *reader = static_cast<AtlasInput *>(context);
    PackAtlasSources *sources = reader->sources;
    AtlasSource *source = sources->head;
    while (source && source->index != static_cast<u32>(input->texture)) {
        source = source->next;
    }
    if (!source) {
        return 0;
    }
    for (u32 layer = 0; layer < sources->layer_count; layer++) {
        const PackAssetLayer *assets = &sources->layers[layer];
        int found;
        if (assets->read == server_pack_resources_read) {
            found = server_pack_resources_input(assets->context, input->path, path, capacity, bytes, file);
        } else if (assets->read == pack_asset_read_native) {
            found = pack_asset_input_native(assets->context, input->path, path, capacity, bytes, file);
        } else {
            return 0;
        }
        if (found < 0) {
            return 0;
        }
        if (!found) {
            continue;
        }
        if (!*bytes || *bytes > SOURCE_BYTES_LIMIT) {
            return 0;
        }
        source->layer = layer;
        return 1;
    }
    return 0;
}

static int queue_source(void *context, const char *path) {
    PackAtlasSources *sources = static_cast<PackAtlasSources *>(context);
    char candidate[WT_FS_MAX_PATH];
    if (!texture_path(path, candidate)) {
        return 0;
    }
    if (find_source(sources, candidate)) {
        return 1;
    }
    NativeInput *input = static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*input) + text_len(candidate) + 1));
    if (!input) {
        return 0;
    }
    AtlasSource *source = add_source(sources, candidate, 0);
    if (!source) {
        s->host.heap_free(input);
        return 0;
    }
    input->bytes = 0;
    input->texture = source->index;
    cp(input->path, candidate, text_len(candidate) + 1);
    input->next = sources->inputs;
    sources->inputs = input;
    return 1;
}

PackAtlasSources *pack_atlas_sources_begin(const PackAssetLayer *layers, u32 count) {
    PackAtlasSources *sources = static_cast<PackAtlasSources *>(s->host.heap_alloc(sizeof(*sources)));
    if (sources) {
        zero(sources, sizeof(*sources));
        sources->layers = layers;
        sources->layer_count = count;
    }
    return sources;
}

int pack_atlas_sources_prepare(PackAtlasSources *sources, NativeJsonValue *metadata) {
    if (!sources || !pack_atlas_metadata_visit_paths(metadata, queue_source, sources)) {
        return 0;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_atlas_sources_atlas_source_inputs(sources->inputs, sources->count));
    AtlasInput reader = {sources, nullptr, 0};
    const PackInputVisitor visitor = {.begin = input_begin,
                                      .data = input_data,
                                      .end = input_end,
                                      .checksum_flags = {},
                                      .checksums = {},
                                      .resolve = resolve_input};
    int valid = pack_input_read(sources->inputs, &visitor, &reader);
    if (reader.bytes) {
        s->host.heap_free(reader.bytes);
    }
    return valid;
}

int pack_atlas_sources_resolve(void *context, const char *path, u32 *index, u32 *width, u32 *height) {
    PackAtlasSources *sources = static_cast<PackAtlasSources *>(context);
    char candidate[WT_FS_MAX_PATH];
    if (!texture_path(path, candidate)) {
        return 0;
    }
    AtlasSource *source = find_source(sources, candidate);
    if (!source) {
        return 0;
    }
    *index = source->index;
    *width = source->width;
    *height = source->height;
    return 1;
}

int pack_atlas_sources_load(void *context, u32 index, PackTexture *texture) {
    PackAtlasSources *sources = static_cast<PackAtlasSources *>(context);
    for (AtlasSource *source = sources->head; source; source = source->next) {
        if (source->index != index) {
            continue;
        }
        if (source->decoded.pixels) {
            u32 size = source->width * source->height * 4;
            texture->pixels = static_cast<u8 *>(s->host.heap_alloc(size));
            if (!texture->pixels) {
                return 0;
            }
            texture->width = source->width;
            texture->height = source->height;
            cp(texture->pixels, source->decoded.pixels, size);
            return 1;
        }
        if (read_source(&sources->layers[source->layer], source->path, texture) != 1) {
            return 0;
        }
        if (texture->width == source->width && texture->height == source->height) {
            return 1;
        }
        pack_texture_release(texture);
        return 0;
    }
    return 0;
}

void pack_atlas_sources_close(PackAtlasSources *sources) {
    if (!sources) {
        return;
    }
    while (sources->inputs) {
        NativeInput *next = sources->inputs->next;
        s->host.heap_free(sources->inputs);
        sources->inputs = next;
    }
    while (sources->head) {
        AtlasSource *source = sources->head;
        sources->head = source->next;
        pack_texture_release(&source->decoded);
        s->host.heap_free(source);
    }
    s->host.heap_free(sources);
}
