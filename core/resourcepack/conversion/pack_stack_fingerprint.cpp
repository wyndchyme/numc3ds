#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_stack_fingerprint.h"
#include "../pack_work.h"
#include "pack_atlas_metadata.h"
#include "pack_asset_fingerprint.h"
#include "pack_fingerprint_cache.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

struct FingerprintPath {
    FingerprintPath *next;
    char name[];
};

struct PackStackFingerprint {
    PackWork work;
    PackStackRecipe recipe;
    PackAssetLayer layers[PACK_STACK_MAX_LAYERS];
    PackGeometryLayer geometry[PACK_STACK_MAX_LAYERS];
    PackGeometryLayer base_geometry;
    const char *geometry_paths[PACK_STACK_MAX_LAYERS];
    u8 digests[PACK_STACK_MAX_LAYERS][32];
    u8 geometry_digests[PACK_STACK_MAX_LAYERS][32];
    Sha256Context hashing[PACK_STACK_MAX_LAYERS];
    NativeJsonValue merged;
    FingerprintPath *paths;
    FingerprintPath *current_path;
    u32 path_count;
    u32 layer;
    u32 stage;
    u32 started, indexed, reads;
    u8 cache_key[32];
    int cache_enabled;
    int complete;
    int failed;
};

void pack_stack_fingerprint_use_cache(PackStackFingerprint *fingerprint, const u8 key[32]) {
    if (!fingerprint || !key) {
        return;
    }
    PackFingerprintRecord *record = static_cast<PackFingerprintRecord *>(s->host.heap_alloc(sizeof(*record)));
    if (!record) {
        return;
    }
    cp(fingerprint->cache_key, key, 32);
    fingerprint->cache_enabled = 1;
    if (pack_fingerprint_cache_read(key, record) && record->layer_count == fingerprint->recipe.layer_count) {
        cp(fingerprint->digests, record->layer_digests, sizeof(fingerprint->digests));
        cp(fingerprint->geometry_digests, record->geometry_digests, sizeof(fingerprint->geometry_digests));
        fingerprint->recipe.geometry_count = record->geometry_count;
        for (u32 index = 0; index < record->geometry_count; index++) {
            u32 layer = record->geometry_layers[index];
            if (layer == record->layer_count) {
                fingerprint->geometry[index] = fingerprint->base_geometry;
            } else {
                fingerprint->geometry[index].assets = fingerprint->layers[layer];
                fingerprint->geometry[index].path = fingerprint->geometry_paths[layer];
            }
        }
        fingerprint->complete = 1;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_stack_fingerprint_fingerprint_cache_hit());
    }
    s->host.heap_free(record);
}

static void cache_fingerprint(PackStackFingerprint *fingerprint) {
    PackFingerprintRecord *record;
    if (!fingerprint->cache_enabled ||
        !(record = static_cast<PackFingerprintRecord *>(s->host.heap_alloc(sizeof(*record))))) {
        return;
    }
    zero(record, sizeof(*record));
    record->layer_count = fingerprint->recipe.layer_count;
    record->geometry_count = fingerprint->recipe.geometry_count;
    cp(record->layer_digests, fingerprint->digests, sizeof(record->layer_digests));
    cp(record->geometry_digests, fingerprint->geometry_digests, sizeof(record->geometry_digests));
    for (u32 index = 0; index < record->geometry_count; index++) {
        record->geometry_layers[index] = record->layer_count;
        for (u32 layer = 0; layer < record->layer_count; layer++) {
            if (fingerprint->geometry[index].assets.context == fingerprint->layers[layer].context &&
                fingerprint->geometry[index].assets.read == fingerprint->layers[layer].read &&
                streq(fingerprint->geometry[index].path, fingerprint->geometry_paths[layer])) {
                record->geometry_layers[index] = layer;
                break;
            }
        }
    }
    pack_fingerprint_cache_write(fingerprint->cache_key, record);
    s->host.heap_free(record);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_stack_fingerprint_fingerprint_ready(
                              reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - fingerprint->started,
                              fingerprint->indexed, fingerprint->reads, fingerprint->path_count));
}

static int fingerprint_failure(PackStackFingerprint *fingerprint, const char *operation, const char *path, int result) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_stack_fingerprint_fingerprint_failed(
                                            operation, fingerprint->stage, fingerprint->layer,
                                            fingerprint->recipe.layer_count, fingerprint->path_count, result, path));
    return -1;
}

static int collect_path(void *context, const char *name) {
    PackStackFingerprint *fingerprint = static_cast<PackStackFingerprint *>(context);
    u32 length = text_len(name);
    if (length > 4 && (streq(name + length - 4, ".png") || streq(name + length - 4, ".tga"))) {
        length -= 4;
    } else if (length > 5 && streq(name + length - 5, ".3dst")) {
        length -= 5;
    }
    if (!length || length + 6 > WT_FS_MAX_PATH) {
        return 0;
    }
    FingerprintPath *path;
    for (path = fingerprint->paths; path; path = path->next) {
        if (text_len(path->name) == length) {
            u32 index = 0;
            while (index < length && path->name[index] == name[index]) {
                index++;
            }
            if (index == length) {
                return 1;
            }
        }
    }
    if (fingerprint->path_count == PACK_ATLAS_TILE_LIMIT) {
        return 0;
    }
    path = static_cast<FingerprintPath *>(s->host.heap_alloc(sizeof(*path) + length + 1));
    if (!path) {
        return 0;
    }
    cp(path->name, name, length);
    path->name[length] = 0;
    path->next = fingerprint->paths;
    fingerprint->paths = path;
    fingerprint->path_count++;
    return 1;
}

static void hash_record(PackStackFingerprint *fingerprint, u32 layer, const char *name, int result,
                        const u8 digest[32]) {
    u32 length = text_len(name);
    sha256_update(&fingerprint->hashing[layer], &length, sizeof(length));
    sha256_update(&fingerprint->hashing[layer], name, length);
    sha256_update(&fingerprint->hashing[layer], &result, sizeof(result));
    if (result == 1) {
        sha256_update(&fingerprint->hashing[layer], digest, 32);
    }
}

static int read_hashed(PackStackFingerprint *fingerprint, u32 layer, const char *name, u8 **bytes, u32 *length,
                       u8 output[32]) {
    PackAssetLayer *assets = &fingerprint->layers[layer];
    fingerprint->reads++;
    *bytes = nullptr;
    *length = 0;
    int result = assets->read(assets->context, name, bytes, length);
    u8 digest[32];
    if (result == 1) {
        if (!*bytes || !*length || *length > 8u * 1024u * 1024u) {
            result = -1;
        } else {
            Sha256Context sha;
            sha256_init(&sha);
            sha256_update(&sha, *bytes, *length);
            sha256_final(&sha, digest);
        }
    }
    hash_record(fingerprint, layer, name, result, digest);
    if (result == 1 && output) {
        cp(output, digest, 32);
    }
    if (result != 1 && *bytes) {
        s->host.heap_free(*bytes);
        *bytes = nullptr;
    }
    if (result < 0) {
        fingerprint_failure(fingerprint, "read", name, result);
    }
    return result;
}

static int digest_hashed(PackStackFingerprint *fingerprint, u32 layer, const char *name, u8 digest[32]) {
    int result = pack_asset_fingerprint(&fingerprint->layers[layer], name, digest);
    if (result == -2) {
        u8 *bytes;
        u32 length;
        result = read_hashed(fingerprint, layer, name, &bytes, &length, digest);
        if (bytes) {
            s->host.heap_free(bytes);
        }
    } else {
        fingerprint->indexed++;
        hash_record(fingerprint, layer, name, result, digest);
    }
    return result;
}

PackStackFingerprint *pack_stack_fingerprint_begin(const PackAssetLayer *layers, const char *const *geometry_paths,
                                                   u32 count, const PackGeometryLayer *base_geometry) {
    if (!layers || !geometry_paths || !count || count >= PACK_STACK_MAX_LAYERS || !base_geometry ||
        !base_geometry->assets.read || !base_geometry->path) {
        return nullptr;
    }
    PackStackFingerprint *fingerprint;
    fingerprint = static_cast<PackStackFingerprint *>(s->host.heap_alloc(sizeof(*fingerprint)));
    if (!fingerprint) {
        return nullptr;
    }
    zero(fingerprint, sizeof(*fingerprint));
    fingerprint->started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    fingerprint->recipe.assets = fingerprint->layers;
    fingerprint->recipe.layer_digests = fingerprint->digests;
    fingerprint->recipe.layer_count = count;
    fingerprint->recipe.geometry = fingerprint->geometry;
    fingerprint->recipe.geometry_digests = fingerprint->geometry_digests;
    fingerprint->base_geometry = *base_geometry;
    for (u32 index = 0; index < count; index++) {
        if (!layers[index].read || !geometry_paths[index]) {
            pack_stack_fingerprint_close(fingerprint);
            return nullptr;
        }
        fingerprint->layers[index] = layers[index];
        fingerprint->geometry_paths[index] = geometry_paths[index];
        sha256_init(&fingerprint->hashing[index]);
    }
    return fingerprint;
}

static int fingerprint_metadata(PackStackFingerprint *fingerprint) {
    const char *name = fingerprint->stage ? "textures/item_texture.json" : "textures/terrain_texture.json";
    u8 *bytes;
    u32 length;
    int result = read_hashed(fingerprint, fingerprint->layer, name, &bytes, &length, nullptr);
    if (result < 0) {
        return -1;
    }
    if (result == 1) {
        NativeJsonValue root;
        result = pack_json_parse(bytes, length, &root);
        s->host.heap_free(bytes);
        if (!result) {
            return fingerprint_failure(fingerprint, "parse_metadata", name, result);
        }
        result = pack_json_merge_defaults(&fingerprint->merged, &root);
        pack_json_release(&root);
        if (!result) {
            return fingerprint_failure(fingerprint, "merge_metadata", name, result);
        }
    }
    fingerprint->layer++;
    if (fingerprint->layer == fingerprint->recipe.layer_count) {
        if (!pack_atlas_metadata_visit_paths(&fingerprint->merged, collect_path, fingerprint)) {
            return fingerprint_failure(fingerprint, "collect_paths", name, 0);
        }
        pack_json_release(&fingerprint->merged);
        zero(&fingerprint->merged, sizeof(fingerprint->merged));
        fingerprint->layer = 0;
        fingerprint->stage++;
        if (fingerprint->stage == 2) {
            fingerprint->current_path = fingerprint->paths;
        }
    }
    return 0;
}

static int fingerprint_texture(PackStackFingerprint *fingerprint) {
    char name[WT_FS_MAX_PATH];
    FingerprintPath *path = fingerprint->current_path;
    if (!path) {
        fingerprint->stage = 3;
        fingerprint->layer = 0;
        return 0;
    }
    u32 stem_length = text_len(path->name);
    cp(name, path->name, stem_length);
    u8 digest[32];
    cp(name + stem_length, ".3dst", 6);
    int result = digest_hashed(fingerprint, fingerprint->layer, name, digest);
    if (result < 0) {
        return -1;
    }
    if (result == 1) {
        /* lower layers cannot affect a texture resolved from this layer
           its presence and bytes already identify the effective source */
        fingerprint->layer = 0;
        fingerprint->current_path = path->next;
        return 0;
    }
    fingerprint->layer++;
    if (fingerprint->layer == fingerprint->recipe.layer_count) {
        fingerprint->layer = 0;
        fingerprint->current_path = path->next;
    }
    return 0;
}

static int advance_fingerprint(void *context) {
    PackStackFingerprint *fingerprint = static_cast<PackStackFingerprint *>(context);
    int result;
    if (!fingerprint || fingerprint->failed) {
        return -1;
    }
    if (fingerprint->complete) {
        return 1;
    }
    if (fingerprint->stage < 2) {
        result = fingerprint_metadata(fingerprint);
    } else if (fingerprint->stage == 2) {
        result = fingerprint_texture(fingerprint);
    } else if (fingerprint->stage == 3) {
        u8 digest[32];
        u32 layer = fingerprint->layer;
        const char *path = fingerprint->geometry_paths[layer];
        result = digest_hashed(fingerprint, layer, path, digest);
        if (result == 1) {
            u32 index = fingerprint->recipe.geometry_count++;
            fingerprint->geometry[index].assets = fingerprint->layers[layer];
            fingerprint->geometry[index].path = path;
            cp(fingerprint->geometry_digests[index], digest, 32);
            result = 0;
        }
        if (result >= 0) {
            sha256_final(&fingerprint->hashing[layer], fingerprint->digests[layer]);
            fingerprint->layer++;
            if (fingerprint->layer == fingerprint->recipe.layer_count) {
                fingerprint->stage = 4;
            }
        }
    } else {
        u8 *bytes = nullptr;
        u32 length = 0;
        PackGeometryLayer *base = &fingerprint->base_geometry;
        u8 identity[32];
        result = pack_asset_fingerprint(&base->assets, base->path, identity);
        if (result == -2) {
            fingerprint->reads++;
            result = base->assets.read(base->assets.context, base->path, &bytes, &length);
            if (result == 1 && bytes && length && length <= 8u * 1024u * 1024u) {
                Sha256Context digest;
                sha256_init(&digest);
                sha256_update(&digest, bytes, length);
                sha256_final(&digest, identity);
            } else {
                result = -1;
            }
        } else {
            fingerprint->indexed++;
        }
        if (result == 1 && fingerprint->recipe.geometry_count < PACK_STACK_MAX_LAYERS) {
            u32 index = fingerprint->recipe.geometry_count++;
            fingerprint->geometry[index] = *base;
            cp(fingerprint->geometry_digests[index], identity, 32);
            fingerprint->complete = 1;
            cache_fingerprint(fingerprint);
        } else {
            result = fingerprint_failure(fingerprint, "base_geometry", base->path, result);
        }
        if (bytes) {
            s->host.heap_free(bytes);
        }
    }
    if (result < 0) {
        fingerprint->failed = 1;
    }
    return result;
}

int pack_stack_fingerprint_step(PackStackFingerprint *fingerprint) {
    if (!fingerprint) {
        return -1;
    }
    if (!fingerprint->work.task && (fingerprint->failed || fingerprint->complete)) {
        return fingerprint->failed ? -1 : 1;
    }
    int result = pack_work_poll(&fingerprint->work, advance_fingerprint, fingerprint);
    if (result < 0) {
        fingerprint->failed = 1;
    }
    return result;
}

const PackStackRecipe *pack_stack_fingerprint_recipe(const PackStackFingerprint *fingerprint) {
    return fingerprint && fingerprint->complete ? &fingerprint->recipe : nullptr;
}

void pack_stack_fingerprint_close(PackStackFingerprint *fingerprint) {
    if (fingerprint) {
        pack_work_close(&fingerprint->work);
        FingerprintPath *path = fingerprint->paths;
        while (path) {
            FingerprintPath *next = path->next;
            s->host.heap_free(path);
            path = next;
        }
        pack_json_release(&fingerprint->merged);
        s->host.heap_free(fingerprint);
    }
}
