#include "pack_native_sources.h"
#include "conversion/pack_json.h"
#include "conversion/pack_prepared_cache.h"
#include "pack_catalogue.h"
#include "../state.h"

struct PackNativeSource {
    PackNativeSource *next;
    char directory[WT_FS_MAX_PATH];
    PackNativeInventory inventory;
    u8 digest[32];
    u32 references;
    int current;
};
constinit static PackNativeSource *sources{};

static int read_identity(const char *directory, PackIdentity *identity) {
    char path[WT_FS_MAX_PATH];
    NativeJsonValue manifest;
    if (!wt_fs_join(path, sizeof(path), directory, "pack_manifest.json") || !pack_json_read(path, &manifest)) {
        return 0;
    }
    int valid = pack_identity_parse(pack_json_member(&manifest, "header"), identity);
    pack_json_release(&manifest);
    return valid;
}

PackNativeSource *pack_native_sources_prepare(const char *directory, const char *uuid, const char *version) {
    auto *source = static_cast<PackNativeSource *>(s->host.heap_alloc(sizeof(PackNativeSource)));
    if (!source) {
        return nullptr;
    }
    zero(source, sizeof(*source));
    source->references = 1;
    PackIdentity identity;
    if (!wt_fs_copy_text(source->directory, sizeof(source->directory), directory) ||
        !pack_native_prepare_inventory(directory, uuid, version, source->digest, nullptr, &source->inventory) ||
        !read_identity(directory, &identity) || !streq(identity.uuid, uuid) || !streq(identity.version, version)) {
        pack_native_sources_release(source);
        return nullptr;
    }
    return source;
}

void pack_native_sources_publish(PackNativeSource *source) {
    for (auto *existing = sources; existing; existing = existing->next) {
        if (existing->current && streq(existing->directory, source->directory)) {
            pack_native_sources_release(source);
            return;
        }
    }
    source->current = 1;
    source->next = sources;
    sources = source;
    pack_native_sources_release(source);
}

u32 pack_native_sources_memory(const PackNativeSource *source) {
    u32 files_size = 0;
    pack_file_digests_data(source->inventory.files, &files_size);
    /* Cold preparation grows the hash allocation in powers of two from 256 */
    u32 hash_capacity = 256;
    while (hash_capacity < source->inventory.count) {
        hash_capacity *= 2;
    }
    return sizeof(*source) + hash_capacity * sizeof(u32) + files_size;
}

PackNativeSource *pack_native_sources_acquire(const char *directory) {
    for (PackNativeSource *source = sources; source; source = source->next) {
        if (source->current && streq(source->directory, directory)) {
            source->references++;
            return source;
        }
    }
    PackIdentity identity;
    if (!read_identity(directory, &identity)) {
        return nullptr;
    }
    PackNativeSource *source = pack_native_sources_prepare(directory, identity.uuid, identity.version);
    if (!source) {
        return nullptr;
    }
    source->current = 1;
    source->next = sources;
    sources = source;
    return source;
}
const PackNativeInventory *pack_native_sources_inventory(const PackNativeSource *source) {
    return &source->inventory;
}
const u8 *pack_native_sources_digest(const PackNativeSource *source) {
    return source->digest;
}
void pack_native_sources_release(PackNativeSource *source) {
    if (source && source->references) {
        source->references--;
    }
    if (source && !source->references && !source->current) {
        s->host.heap_free(source->inventory.hashes);
        pack_file_digests_close(source->inventory.files);
        s->host.heap_free(source);
    }
}
