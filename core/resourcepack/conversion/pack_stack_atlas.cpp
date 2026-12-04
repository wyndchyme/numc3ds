#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_stack_atlas.h"
#include "pack_stack_cache.h"
#include "pack_atlas_metadata.h"
#include "pack_atlas_sources.h"
#include "pack_binary_json.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { STACK_LAYER_LIMIT = PACK_STACK_MAX_LAYERS, STACK_RESOURCE_BYTES = 8 * 1024 * 1024 };

struct PackStackAtlas {
    PackAssetLayer *layers;
    u32 layer_count;
    u32 next_layer;
    NativeJsonValue merged;
    PackAtlasMetadata *metadata;
    PackAtlasBuild *build;
    PackAtlasSources *sources;
    char metadata_path[WT_FS_MAX_PATH];
    char texture_output[WT_FS_MAX_PATH];
    char uv_output[WT_FS_MAX_PATH];
    int has_metadata;
    int failed;
    int complete;
    u32 started, sources_ms, layout_ms, build_ms;
};

static void atlas_failure(const PackStackAtlas *atlas, const char *operation, const char *path, u32 layer) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_stack_atlas_atlas_failed(operation, atlas->metadata_path, path, layer));
}

static int read_layer(const PackAssetLayer *layer, const char *path, u8 **bytes, u32 *length) {
    *bytes = nullptr;
    *length = 0;
    int result = layer->read(layer->context, path, bytes, length);
    if (result == 1 && (!*bytes || !*length || *length > STACK_RESOURCE_BYTES)) {
        result = -1;
    }
    if (result != 1 && *bytes) {
        s->host.heap_free(*bytes);
        *bytes = nullptr;
    }
    return result;
}

PackStackAtlas *pack_stack_atlas_begin(const PackAssetLayer *layers, u32 layer_count, const char *metadata_path,
                                       const char *texture_output, const char *uv_output) {
    if (!layers || !layer_count || layer_count > STACK_LAYER_LIMIT || !metadata_path || !texture_output || !uv_output ||
        !wt_fs_validate_relative(metadata_path)) {
        return nullptr;
    }
    for (u32 index = 0; index < layer_count; index++) {
        if (!layers[index].read) {
            return nullptr;
        }
    }
    PackStackAtlas *atlas;
    atlas = static_cast<PackStackAtlas *>(s->host.heap_alloc(sizeof(*atlas)));
    if (!atlas) {
        return nullptr;
    }
    zero(atlas, sizeof(*atlas));
    atlas->started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    atlas->layers = static_cast<PackAssetLayer *>(s->host.heap_alloc(layer_count * sizeof(*layers)));
    if (!atlas->layers || !wt_fs_copy_text(atlas->metadata_path, sizeof(atlas->metadata_path), metadata_path) ||
        !wt_fs_copy_text(atlas->texture_output, sizeof(atlas->texture_output), texture_output) ||
        !wt_fs_copy_text(atlas->uv_output, sizeof(atlas->uv_output), uv_output)) {
        pack_stack_atlas_close(atlas);
        return nullptr;
    }
    cp(atlas->layers, layers, layer_count * sizeof(*layers));
    atlas->layer_count = layer_count;
    atlas->sources = pack_atlas_sources_begin(atlas->layers, layer_count);
    if (!atlas->sources) {
        pack_stack_atlas_close(atlas);
        return nullptr;
    }
    return atlas;
}

int pack_stack_atlas_step(PackStackAtlas *atlas) {
    const char *operation = "read_metadata";
    if (!atlas || atlas->failed) {
        return -1;
    }
    if (atlas->complete) {
        return 1;
    }
    {
        if (atlas->next_layer < atlas->layer_count) {
            NativeJsonValue metadata = {};
            u8 *bytes;
            u32 length;
            int result = read_layer(&atlas->layers[atlas->next_layer++], atlas->metadata_path, &bytes, &length);
            if (result < 0) {
                goto failure;
            }
            if (!result) {
                return 0;
            }
            operation = "parse_metadata";
            result = pack_json_parse(bytes, length, &metadata);
            s->host.heap_free(bytes);
            if (result) {
                operation = "merge_metadata";
                result = pack_json_merge_defaults(&atlas->merged, &metadata);
            }
            pack_json_release(&metadata);
            if (!result) {
                goto failure;
            }
            atlas->has_metadata = 1;
            return 0;
        }
        if (!atlas->build) {
            operation = "missing_metadata";
            if (!atlas->has_metadata) {
                goto failure;
            }
            operation = "prepare_metadata";
            u32 started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
            if (!pack_atlas_sources_prepare(atlas->sources, &atlas->merged)) {
                goto failure;
            }
            atlas->sources_ms = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started;
            started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
            atlas->metadata = pack_atlas_metadata_create(&atlas->merged, pack_atlas_sources_resolve, atlas->sources);
            if (!atlas->metadata) {
                goto failure;
            }
            operation = "begin_atlas";
            atlas->build = pack_atlas_build_begin(atlas->texture_output, atlas->uv_output,
                                                  pack_atlas_metadata_description(atlas->metadata),
                                                  pack_atlas_sources_load, atlas->sources);
            if (!atlas->build) {
                goto failure;
            }
            atlas->layout_ms = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started;
            return 0;
        }
        operation = "build_atlas";
        u32 started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        int result = pack_atlas_build_step(atlas->build);
        atlas->build_ms += reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started;
        if (result < 0) {
            goto failure;
        }
        atlas->complete = result == 1;
        if (atlas->complete) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                  diagnostic_pack_stack_atlas_atlas_timing(
                                      reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - atlas->started,
                                      atlas->sources_ms, atlas->layout_ms, atlas->build_ms));
        }
        return result;
    }
failure:
    atlas_failure(atlas, operation, atlas->texture_output, atlas->next_layer);
    atlas->failed = 1;
    pack_atlas_build_close(atlas->build);
    atlas->build = nullptr;
    return -1;
}

void pack_stack_atlas_close(PackStackAtlas *atlas) {
    if (atlas) {
        pack_atlas_build_close(atlas->build);
        pack_atlas_metadata_close(atlas->metadata);
        pack_json_release(&atlas->merged);
        pack_atlas_sources_close(atlas->sources);
        if (atlas->layers) {
            s->host.heap_free(atlas->layers);
        }
        s->host.heap_free(atlas);
    }
}

int pack_stack_atlas_write_metadata(PackStackAtlas *atlas, const char *path) {
    char binary[WT_FS_MAX_PATH];
    u32 length = path ? text_len(path) : 0;
    if (!atlas || !atlas->complete || !path) {
        return 0;
    }
    if (length < 5 || length + 2 > sizeof(binary) || !streq(path + length - 5, ".json")) {
        return 0;
    }
    cp(binary, path, length - 5);
    cp(binary + length - 5, ".bjson", 7);
    return pack_json_set_uint(&atlas->merged, "num_mip_levels", pack_atlas_build_mip_count(atlas->build)) &&
           pack_json_write(path, &atlas->merged) && pack_binary_json_write(binary, &atlas->merged);
}
