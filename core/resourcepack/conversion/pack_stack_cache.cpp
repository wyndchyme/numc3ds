#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "../pack_storage_cache.h"
#include "../pack_work.h"
#include "pack_stack_cache.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { STACK_CACHE_REVISION = 7, STACK_ARTIFACT_COUNT = 9 };
static const char *const artifact_names[STACK_ARTIFACT_COUNT] = {"terrain.3dst", "terrain.uvs",   "terrain.json",
                                                                 "items.3dst",   "items.uvs",     "items.json",
                                                                 "geometry.bin", "terrain.bjson", "items.bjson"};

struct StackCacheMarker {
    u32 magic;
    u32 revision;
    u8 digest[32];
    u32 sizes[STACK_ARTIFACT_COUNT];
};

struct PackStackCache {
    PackWork work;
    PackStackRecipe recipe;
    StackCacheMarker marker;
    char directory[WT_FS_MAX_PATH];
    PackStackAtlas *atlas;
    PackGeometryMerge *geometry;
    u32 stage;
    int created;
    int failed;
    int complete;
};

static void cache_failure(const PackStackCache *cache, const char *operation) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_stack_cache_failure(operation, cache != nullptr, cache ? cache->stage : 0,
                                                         cache ? cache->directory : nullptr));
}

static void pack_stack_cache_digest(const PackStackRecipe *recipe, u8 output[32]) {
    Sha256Context digest;
    const u32 revision = STACK_CACHE_REVISION;
    sha256_init(&digest);
    sha256_update(&digest, &revision, sizeof(revision));
    sha256_update(&digest, &recipe->layer_count, sizeof(recipe->layer_count));
    for (u32 index = 0; index < recipe->layer_count; index++) {
        sha256_update(&digest, recipe->layer_digests[index], 32);
    }
    sha256_update(&digest, &recipe->geometry_count, sizeof(recipe->geometry_count));
    /* the geometry source can differ from the texture source within a native
       pack, include its path and order as well as the layer content digests */
    for (u32 index = 0; index < recipe->geometry_count; index++) {
        u32 length = text_len(recipe->geometry[index].path);
        sha256_update(&digest, recipe->geometry_digests[index], 32);
        sha256_update(&digest, &length, sizeof(length));
        sha256_update(&digest, recipe->geometry[index].path, length);
    }
    sha256_final(&digest, output);
}

static int cache_directory(const u8 digest[32], char *directory) {
    static const char digits[] = "0123456789abcdef";
    char name[65];
    for (u32 index = 0; index < 32; index++) {
        name[index * 2u] = digits[digest[index] >> 4];
        name[index * 2u + 1u] = digits[digest[index] & 15u];
    }
    name[64] = 0;
    return wt_fs_join(directory, WT_FS_MAX_PATH, pack_storage_cache_root(PACK_STORAGE_STACKS), name);
}

static int cache_ready(PackStackCache *cache) {
    char path[WT_FS_MAX_PATH];
    StackCacheMarker stored;
    WtFsFile file;
    if (!wt_fs_join(path, sizeof(path), cache->directory, ".stack-ready") || !wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long size;
    u32 read;
    int valid = wt_fs_get_file_size(&file, &size) && size == sizeof(stored) &&
                wt_fs_read(&file, 0, &stored, sizeof(stored), &read) && read == sizeof(stored);
    wt_fs_close_file(&file);
    if (!valid || stored.magic != cache->marker.magic || stored.revision != cache->marker.revision) {
        return 0;
    }
    for (u32 index = 0; index < 32; index++) {
        if (stored.digest[index] != cache->marker.digest[index]) {
            return 0;
        }
    }
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    u32 found = 0;
    int count;
    /* cache artifacts live on SDMC, whose directory entries include file sizes */
    if (!wt_fs_open_directory(cache->directory, &directory)) {
        return 0;
    }
    for (;;) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            break;
        }
        if (!count) {
            break;
        }
        for (int entry = 0; entry < count; entry++) {
            if (wt_fs_entry_is_directory(&entries[entry]) ||
                !wt_fs_entry_name_utf8(&entries[entry], path, sizeof(path))) {
                continue;
            }
            for (u32 index = 0; index < STACK_ARTIFACT_COUNT; index++) {
                if (streq(path, artifact_names[index]) && stored.sizes[index] &&
                    wt_fs_entry_size(&entries[entry]) == stored.sizes[index]) {
                    found |= 1u << index;
                }
            }
        }
        if (found == (1u << STACK_ARTIFACT_COUNT) - 1u) {
            break;
        }
    }
    wt_fs_close_directory(&directory);
    if (found != (1u << STACK_ARTIFACT_COUNT) - 1u) {
        return 0;
    }
    cache->marker = stored;
    return 1;
}

PackStackCache *pack_stack_cache_begin(const PackStackRecipe *recipe) {
    if (!recipe || !recipe->assets || !recipe->layer_digests || !recipe->layer_count ||
        recipe->layer_count >= PACK_STACK_MAX_LAYERS || !recipe->geometry || !recipe->geometry_digests ||
        !recipe->geometry_count || recipe->geometry_count > PACK_STACK_MAX_LAYERS) {
        cache_failure(nullptr, "recipe");
        return nullptr;
    }
    for (u32 index = 0; index < recipe->layer_count; index++) {
        if (!recipe->assets[index].read) {
            cache_failure(nullptr, "asset_reader");
            return nullptr;
        }
    }
    for (u32 index = 0; index < recipe->geometry_count; index++) {
        if (!recipe->geometry[index].assets.read || !recipe->geometry[index].path ||
            !wt_fs_validate_relative(recipe->geometry[index].path)) {
            cache_failure(nullptr, "geometry_reader");
            return nullptr;
        }
    }
    if (!wt_fs_mount_sdmc()) {
        cache_failure(nullptr, "mount_sdmc");
        return nullptr;
    }
    PackStackCache *cache;
    cache = static_cast<PackStackCache *>(s->host.heap_alloc(sizeof(*cache)));
    if (!cache) {
        cache_failure(nullptr, "allocate");
        return nullptr;
    }
    zero(cache, sizeof(*cache));
    cache->recipe = *recipe;
    cache->marker.magic = 0x534D504Eu;
    cache->marker.revision = STACK_CACHE_REVISION;
    pack_stack_cache_digest(recipe, cache->marker.digest);
    if (!cache_directory(cache->marker.digest, cache->directory)) {
        cache_failure(cache, "identity");
        goto failure;
    }
    if (cache_ready(cache)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_stack_cache_stack_cache_hit(cache->directory));
        cache->complete = 1;
        return cache;
    }
    if (wt_fs_exists(cache->directory, nullptr) && !wt_fs_delete_tree(cache->directory)) {
        cache_failure(cache, "remove_incomplete");
        goto failure;
    }
    cache->created = 1;
    if (!wt_fs_mkdirs(cache->directory)) {
        cache_failure(cache, "create_directory");
        goto failure;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_stack_cache_stack_compile_begin(recipe->layer_count, recipe->geometry_count));
    return cache;
failure:
    pack_stack_cache_close(cache);
    return nullptr;
}

static int begin_atlas(PackStackCache *cache, int items) {
    char texture[WT_FS_MAX_PATH];
    char coordinates[WT_FS_MAX_PATH];
    u32 index = items ? 3 : 0;
    if (!wt_fs_join(texture, sizeof(texture), cache->directory, artifact_names[index]) ||
        !wt_fs_join(coordinates, sizeof(coordinates), cache->directory, artifact_names[index + 1u])) {
        return 0;
    }
    cache->atlas = pack_stack_atlas_begin(cache->recipe.assets, cache->recipe.layer_count,
                                          items ? "textures/item_texture.json" : "textures/terrain_texture.json",
                                          texture, coordinates);
    return cache->atlas != nullptr;
}

static int commit_cache(PackStackCache *cache) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file;
    long long size;
    for (u32 index = 0; index < STACK_ARTIFACT_COUNT; index++) {
        if (!wt_fs_join(path, sizeof(path), cache->directory, artifact_names[index]) || !wt_fs_file_size(path, &size) ||
            size <= 0 || size > 0x7FFFFFFFLL) {
            return 0;
        }
        cache->marker.sizes[index] = static_cast<u32>(size);
    }
    if (!wt_fs_join(path, sizeof(path), cache->directory, ".stack-ready") ||
        !wt_fs_create_file(path, sizeof(cache->marker)) || !wt_fs_open_file(path, 1, &file)) {
        return 0;
    }
    u32 written;
    int success =
        wt_fs_write(&file, 0, &cache->marker, sizeof(cache->marker), &written) && written == sizeof(cache->marker);
    wt_fs_close_file(&file);
    return success;
}

static int advance_stack_cache(void *context) {
    PackStackCache *cache = static_cast<PackStackCache *>(context);
    char path[WT_FS_MAX_PATH];
    const char *operation = "begin_atlas";
    int result;
    if (!cache || cache->failed) {
        return -1;
    }
    if (cache->complete) {
        return 1;
    }
    if (cache->stage < 2) {
        if (!cache->atlas) {
            if (!begin_atlas(cache, cache->stage == 1)) {
                goto failure;
            }
            return 0;
        }
        operation = "build_atlas";
        result = pack_stack_atlas_step(cache->atlas);
        if (result < 0) {
            goto failure;
        }
        if (!result) {
            return 0;
        }
        u32 metadata_index = cache->stage == 1 ? 5 : 2;
        operation = "write_metadata";
        if (!wt_fs_join(path, sizeof(path), cache->directory, artifact_names[metadata_index]) ||
            !pack_stack_atlas_write_metadata(cache->atlas, path)) {
            goto failure;
        }
        pack_stack_atlas_close(cache->atlas);
        cache->atlas = nullptr;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_stack_cache_atlas_ready(cache->stage));
        cache->stage++;
        return 0;
    }
    if (!cache->geometry) {
        operation = "begin_geometry";
        if (!wt_fs_join(path, sizeof(path), cache->directory, artifact_names[6])) {
            goto failure;
        }
        cache->geometry = pack_geometry_merge_begin(path, cache->recipe.geometry, cache->recipe.geometry_count);
        if (!cache->geometry) {
            goto failure;
        }
        return 0;
    }
    operation = "merge_geometry";
    result = pack_geometry_merge_step(cache->geometry);
    if (result < 0) {
        goto failure;
    }
    if (!result) {
        return 0;
    }
    operation = "commit";
    if (!commit_cache(cache)) {
        goto failure;
    }
    cache->complete = 1;
    return 1;
failure:
    cache_failure(cache, operation);
    cache->failed = 1;
    pack_stack_atlas_close(cache->atlas);
    cache->atlas = nullptr;
    pack_geometry_merge_close(cache->geometry);
    cache->geometry = nullptr;
    if (cache->created) {
        wt_fs_delete_tree(cache->directory);
        cache->created = 0;
    }
    return -1;
}

int pack_stack_cache_step(PackStackCache *cache) {
    if (!cache) {
        return -1;
    }
    if (!cache->work.task && (cache->complete || cache->failed)) {
        return cache->failed ? -1 : 1;
    }
    int result = pack_work_poll(&cache->work, advance_stack_cache, cache);
    if (result < 0) {
        cache->failed = 1;
    }
    return result;
}

const char *pack_stack_cache_path(const PackStackCache *cache) {
    return cache && cache->complete ? cache->directory : nullptr;
}

void pack_stack_cache_close(PackStackCache *cache) {
    if (cache) {
        pack_work_close(&cache->work);
        pack_stack_atlas_close(cache->atlas);
        pack_geometry_merge_close(cache->geometry);
        if (cache->created && !cache->complete) {
            wt_fs_delete_tree(cache->directory);
        }
        s->host.heap_free(cache);
    }
}
