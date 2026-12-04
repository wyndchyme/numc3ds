#include "conversion/pack_input_file.h"
#include "pack_storage_cache.h"
#include "storage/pack_store.h"
#include "server_pack_resources.h"
#include "conversion/pack_asset_reader.h"
#include "conversion/pack_native_prepare.h"
#include "conversion/pack_json.h"
#include "pack_catalogue.h"
#include "pack_work.h"
#include "pack_native_sources.h"
#include "resource_pack_startup.h"
#include "resource_pack_discovery.h"
#include "../state.h"
#include "../world_transfer/world_transfer_fs.h"

enum { SERVER_RESOURCE_LIMIT = 160 };

struct ServerPackResources {
    void *pack;
    char assets[WT_FS_MAX_PATH];
    char compiled[WT_FS_MAX_PATH];
    u32 *asset_hashes;
    u32 asset_count;
    u32 *compiled_hashes;
    u32 compiled_count;
    int native_pending;
    u64 asset_bytes;
    u8 native_digest[32];
    int has_native_digest;
    PackFileDigests *files;
    PackNativeSource *source;
    u32 modules;
};

constinit static ServerPackResources *resources[SERVER_RESOURCE_LIMIT]{};
constinit static char active_compiled[WT_FS_MAX_PATH]{};
constinit static u32 *active_hashes{};
constinit static u32 active_count{};

static int index_contains(const u32 *hashes, u32 count, const char *relative) {
    u32 hash = resource_pack_joaat_hash(relative);
    u32 first = 0;
    u32 end = count;
    while (first < end) {
        u32 middle = first + (end - first) / 2;
        if (hashes[middle] == hash) {
            return 1;
        }
        if (hashes[middle] < hash) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return 0;
}

static ServerPackResources *find_resources(void *pack) {
    if (!pack) {
        return nullptr;
    }
    for (u32 index = 0; index < SERVER_RESOURCE_LIMIT; index++) {
        if (resources[index] && resources[index]->pack == pack) {
            return resources[index];
        }
    }
    return nullptr;
}

static int bind_resources(void *pack, const char *assets, const char *compiled, int native) {
    u32 index = 0;
    if (!pack || !assets || find_resources(pack)) {
        return 0;
    }
    while (index < SERVER_RESOURCE_LIMIT && resources[index]) {
        index++;
    }
    if (index == SERVER_RESOURCE_LIMIT) {
        return 0;
    }
    ServerPackResources *binding;
    binding = static_cast<ServerPackResources *>(s->host.heap_alloc(sizeof(*binding)));
    if (!binding) {
        return 0;
    }
    zero(binding, sizeof(*binding));
    binding->pack = pack;
    if (!wt_fs_copy_text(binding->assets, sizeof(binding->assets), assets) ||
        (compiled && !wt_fs_copy_text(binding->compiled, sizeof(binding->compiled), compiled))) {
        s->host.heap_free(binding);
        return 0;
    }
    char manifest_path[WT_FS_MAX_PATH];
    NativeJsonValue manifest;
    int have_manifest = wt_fs_join(manifest_path, sizeof(manifest_path), assets, "pack_manifest.json") &&
                        pack_json_read(manifest_path, &manifest);
    if (!have_manifest) {
        have_manifest = wt_fs_join(manifest_path, sizeof(manifest_path), assets, "manifest.json") &&
                        pack_json_read(manifest_path, &manifest);
    }
    if (have_manifest) {
        binding->modules = pack_manifest_module_types(&manifest);
        pack_json_release(&manifest);
    }
    if (!binding->modules) {
        s->host.heap_free(binding);
        return 0;
    }
    /* Downloaded caches are immutable, inventory each cache once for atlas lookup */
    binding->native_pending = native;
    if (!native) {
        binding->asset_count = resource_pack_build_inventory(assets, &binding->asset_hashes, &binding->asset_bytes);
    }
    if (!native && !binding->asset_count) {
        s->host.heap_free(binding);
        return 0;
    }
    if (compiled) {
        binding->compiled_count = resource_pack_build_resindex(compiled, &binding->compiled_hashes);
        if (!binding->compiled_count) {
            s->host.heap_free(binding->asset_hashes);
            s->host.heap_free(binding);
            return 0;
        }
    }
    resources[index] = binding;
    return 1;
}

u32 server_pack_resources_module_types(void *pack) {
    const ServerPackResources *binding = find_resources(pack);
    return binding ? binding->modules : 0;
}

int server_pack_resources_bind(void *pack, const char *assets, const char *compiled) {
    return bind_resources(pack, assets, compiled, 0);
}

int server_pack_resources_bind_native(void *pack, const char *assets) {
    return bind_resources(pack, assets, nullptr, 1);
}

int server_pack_resources_prepare_native(void *pack) {
    resource_pack_startup_wait_sources();
    ServerPackResources *binding = find_resources(pack);
    if (!binding) {
        return 0;
    }
    if (!binding->native_pending) {
        return 1;
    }
    PackNativeSource *source = pack_native_sources_acquire(binding->assets);
    if (!source) {
        return 0;
    }
    if (binding->source) {
        pack_native_sources_release(binding->source);
    } else {
        if (binding->asset_hashes) {
            s->host.heap_free(binding->asset_hashes);
        }
        pack_file_digests_close(binding->files);
    }
    const PackNativeInventory *inventory = pack_native_sources_inventory(source);
    binding->source = source;
    binding->asset_hashes = inventory->hashes;
    binding->asset_count = inventory->count;
    binding->asset_bytes = inventory->bytes;
    binding->files = inventory->files;
    cp(binding->native_digest, pack_native_sources_digest(source), 32);
    binding->native_pending = 0;
    binding->has_native_digest = 1;
    return 1;
}

int server_pack_resources_prepared_digest(void *pack, u8 digest[32]) {
    ServerPackResources *binding = find_resources(pack);
    if (!binding || binding->native_pending || !binding->has_native_digest || !digest) {
        return 0;
    }
    cp(digest, binding->native_digest, 32);
    return 1;
}

int server_pack_resources_size(void *pack, u64 *bytes) {
    ServerPackResources *binding = find_resources(pack);
    if (!binding || !bytes) {
        return 0;
    }
    if (binding->native_pending && !server_pack_resources_prepare_native(pack)) {
        return 0;
    }
    *bytes = binding->asset_bytes;
    return 1;
}

void server_pack_resources_unbind(void *pack) {
    for (u32 index = 0; index < SERVER_RESOURCE_LIMIT; index++) {
        if (resources[index] && resources[index]->pack == pack) {
            if (resources[index]->source) {
                pack_native_sources_release(resources[index]->source);
            } else {
                pack_file_digests_close(resources[index]->files);
                s->host.heap_free(resources[index]->asset_hashes);
            }
            if (resources[index]->compiled_hashes) {
                s->host.heap_free(resources[index]->compiled_hashes);
            }
            s->host.heap_free(resources[index]);
            resources[index] = nullptr;
            return;
        }
    }
}

struct FileDigestJob {
    const char *path;
    PackFileDigests *files;
};
static int scan_file_digests(void *context) {
    FileDigestJob *job = static_cast<FileDigestJob *>(context);
    job->files = pack_file_digests_scan(job->path);
    return job->files ? 1 : -1;
}
int server_pack_resources_content_digest(void *pack, const char *path, u8 digest[32]) {
    ServerPackResources *binding = find_resources(pack);
    if (!binding || (binding->native_pending && !server_pack_resources_prepare_native(pack))) {
        return -1;
    }
    if (!binding->files) {
        FileDigestJob job = {binding->assets, nullptr};
        if (pack_work_run(scan_file_digests, &job) != 1) {
            return -1;
        }
        binding->files = job.files;
    }
    return pack_file_digests_find(binding->files, path, digest, nullptr);
}

int server_pack_resources_input(void *pack, const char *resource, char *path, u32 capacity, u32 *bytes,
                                PackInputFile *file) {
    ServerPackResources *binding = find_resources(pack);
    if (!binding || binding->native_pending) {
        return -1;
    }
    if (!binding->files) {
        if (!server_pack_resources_path(pack, resource, path, capacity)) {
            return 0;
        }
        return pack_input_file_open_sized(path, file, bytes) ? 1 : -1;
    }
    int found = pack_file_digests_find(binding->files, resource, nullptr, bytes);
    char logical[WT_FS_MAX_PATH];
    return found == 1 ? (wt_fs_join(logical, sizeof(logical), binding->assets, resource) &&
                                 pack_store_path(path, capacity, logical)
                             ? 1
                             : -1)
                      : found;
}

int server_pack_resources_set_compiled(void *pack, const char *compiled) {
    ServerPackResources *binding = find_resources(pack);
    u32 *hashes = nullptr;
    if (!binding || !compiled || text_len(compiled) >= sizeof(binding->compiled)) {
        return 0;
    }
    u32 count = resource_pack_build_resindex(compiled, &hashes);
    if (!count) {
        return 0;
    }
    if (binding->compiled_hashes) {
        s->host.heap_free(binding->compiled_hashes);
    }
    binding->compiled_hashes = hashes;
    binding->compiled_count = count;
    wt_fs_copy_text(binding->compiled, sizeof(binding->compiled), compiled);
    return 1;
}

int server_pack_resources_read(void *pack, const char *resource, u8 **bytes, u32 *length) {
    ServerPackResources *binding = find_resources(pack);
    if (!bytes || !length) {
        return -1;
    }
    *bytes = nullptr;
    *length = 0;
    if (!binding || !resource || !wt_fs_validate_relative(resource)) {
        return -1;
    }
    if (binding->native_pending && !server_pack_resources_prepare_native(pack)) {
        return -1;
    }
    if (!index_contains(binding->asset_hashes, binding->asset_count, resource)) {
        return 0;
    }
    /* exact paths preserve fingerprint contents and layer priority, native
       PNG-to-3DST aliases belong only in the presentation lookup below */
    return pack_asset_read_sd(binding->assets, resource, bytes, length);
}

int server_pack_resources_contains(void *pack) {
    return find_resources(pack) != nullptr;
}

const char *server_pack_resources_directory(void *pack) {
    ServerPackResources *binding = find_resources(pack);
    return binding ? binding->assets : nullptr;
}

static int hexadecimal_hash(const char *text) {
    for (u32 index = 0; index < 8; index++) {
        char digit = text[index];
        if (!digit ||
            !((digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f') || (digit >= 'A' && digit <= 'F'))) {
            return 0;
        }
    }
    return 1;
}

static const char *compiled_resource(const char *name) {
    static const char *const atlas_prefixes[] = {"atlas/atlas.terrain.meta_", "atlas/atlas.items.meta_"};
    if (streq(name, "textures/terrain_texture.json")) {
        return "terrain.json";
    }
    if (streq(name, "textures/item_texture.json")) {
        return "items.json";
    }
    if (streq(name, "textures/terrain_texture.bjson")) {
        return "terrain.bjson";
    }
    if (streq(name, "textures/item_texture.bjson")) {
        return "items.bjson";
    }
    for (u32 index = 0; index < 2; index++) {
        u32 prefix_length = text_len(atlas_prefixes[index]);
        u32 length = text_len(name);
        int matches = length >= prefix_length + 8u;
        for (u32 character = 0; matches && character < prefix_length; character++) {
            matches = name[character] == atlas_prefixes[index][character];
        }
        if (!matches || !hexadecimal_hash(name + prefix_length)) {
            continue;
        }
        const char *suffix = name + prefix_length + 8u;
        if (streq(suffix, ".uvs")) {
            return index ? "items.uvs" : "terrain.uvs";
        }
        if (streq(suffix, "_0.png") || streq(suffix, "_0.3dst")) {
            return index ? "items.3dst" : "terrain.3dst";
        }
    }
    static const char geometry_prefix[] = "tessellatedtextures/uvs_";
    u32 prefix_length = sizeof(geometry_prefix) - 1u;
    if (text_len(name) == prefix_length + 12u) {
        int matches = 1;
        for (u32 character = 0; matches && character < prefix_length; character++) {
            matches = name[character] == geometry_prefix[character];
        }
        if (matches && hexadecimal_hash(name + prefix_length) && streq(name + prefix_length + 8u, ".bin")) {
            return "geometry.bin";
        }
    }
    return nullptr;
}

static int indexed_path(char *path, u32 capacity, const char *directory, const char *relative, const u32 *hashes,
                        u32 count) {
    char logical[WT_FS_MAX_PATH];
    return index_contains(hashes, count, relative) && wt_fs_join(logical, sizeof(logical), directory, relative) &&
           pack_store_path(path, capacity, logical);
}

int server_pack_resources_activate(const char *compiled) {
    u32 *hashes = nullptr;
    if (!compiled || text_len(compiled) >= sizeof(active_compiled)) {
        return 0;
    }
    u32 count = resource_pack_build_resindex(compiled, &hashes);
    if (!count) {
        return 0;
    }
    server_pack_resources_deactivate();
    active_hashes = hashes;
    active_count = count;
    wt_fs_copy_text(active_compiled, sizeof(active_compiled), compiled);
    return 1;
}

void server_pack_resources_deactivate() {
    if (active_hashes) {
        s->host.heap_free(active_hashes);
        active_hashes = nullptr;
    }
    active_count = 0;
    active_compiled[0] = 0;
}

int server_pack_resources_compiled_path(const char *resource, char *path, u32 capacity) {
    if (!active_compiled[0] || !resource || !wt_fs_validate_relative(resource)) {
        return 0;
    }
    const char *name = compiled_resource(resource);
    return name && indexed_path(path, capacity, active_compiled, name, active_hashes, active_count);
}

int server_pack_resources_texture_path(const char *resource, char *path, u32 capacity) {
    const char *name = nullptr;
    if (!resource || !path) {
        return 0;
    }
    char logical[WT_FS_MAX_PATH];
    if (!pack_store_logical(logical, sizeof(logical), resource)) {
        return 0;
    }
    resource = logical;
    for (u32 i = 0; i < SERVER_RESOURCE_LIMIT; i++) {
        ServerPackResources *binding = resources[i];
        if (!binding) {
            continue;
        }
        u32 length = text_len(binding->assets);
        if (length && binding->assets[length - 1] == '/') {
            length--;
        }
        if (text_len(resource) <= length || __builtin_memcmp(resource, binding->assets, length) ||
            resource[length] != '/') {
            continue;
        }
        const char *relative = resource + length + 1;
        if (!streq(relative, "pack_icon.png") && !streq(relative, "pack_icon.3dst")) {
            continue;
        }
        if (binding->native_pending && !server_pack_resources_prepare_native(binding->pack)) {
            return 0;
        }
        if (!indexed_path(path, capacity, binding->assets, "pack_icon.3dst", binding->asset_hashes,
                          binding->asset_count)) {
            return 0;
        }
        u32 end = text_len(path);
        cp(path + end - 5, ".png", 5);
        return 1;
    }
    if (!active_compiled[0]) {
        return 0;
    }
    u32 root_length = text_len(active_compiled);
    u32 index = 0;
    while (index < root_length && resource[index] == active_compiled[index]) {
        index++;
    }
    if (index == root_length && resource[index] == '/') {
        const char *relative = resource + index + 1;
        if (streq(relative, "terrain.png") || streq(relative, "terrain.3dst")) {
            name = "terrain.3dst";
        } else if (streq(relative, "items.png") || streq(relative, "items.3dst")) {
            name = "items.3dst";
        }
    } else if (wt_fs_validate_relative(resource)) {
        const char *compiled = compiled_resource(resource);
        if (compiled && (streq(compiled, "terrain.3dst") || streq(compiled, "items.3dst"))) {
            name = compiled;
        }
    }
    if (!name || !indexed_path(path, capacity, active_compiled, name, active_hashes, active_count)) {
        return 0;
    }
    u32 length = text_len(path);
    cp(path + length - 5u, ".png", 5);
    return 1;
}

int server_pack_resources_path(void *pack, const char *resource, char *path, u32 capacity) {
    ServerPackResources *binding = find_resources(pack);
    if (!binding || !resource || !path || !capacity || !wt_fs_validate_relative(resource)) {
        return 0;
    }
    if (binding->native_pending && !server_pack_resources_prepare_native(pack)) {
        return 0;
    }
    if (streq(resource, "manifest.json") || streq(resource, "pack_manifest.json")) {
        return indexed_path(path, capacity, binding->assets, "pack_manifest.json", binding->asset_hashes,
                            binding->asset_count);
    }
    const char *compiled = compiled_resource(resource);
    if (compiled && binding->compiled[0]) {
        return indexed_path(path, capacity, binding->compiled, compiled, binding->compiled_hashes,
                            binding->compiled_count);
    }
    u32 length = text_len(resource);
    if (length > 4 && (streq(resource + length - 4, ".png") || streq(resource + length - 4, ".tga"))) {
        char converted[WT_FS_MAX_PATH];
        if (length + 2u > sizeof(converted)) {
            return 0;
        }
        cp(converted, resource, length - 4u);
        cp(converted + length - 4u, ".3dst", 6);
        if (indexed_path(path, capacity, binding->assets, converted, binding->asset_hashes, binding->asset_count)) {
            return 1;
        }
    }
    return indexed_path(path, capacity, binding->assets, resource, binding->asset_hashes, binding->asset_count);
}
