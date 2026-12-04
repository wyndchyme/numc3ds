#include "host_pack_source.h"
#include "../seams.h"
#include "../network/auth/crypto.h"

int host_pack_source_directory(const PackCatalogueEntry *pack, char *directory, u32 capacity) {
    if (pack->builtin_index < 0) {
        return wt_fs_copy_text(directory, capacity, pack->directory);
    }
    static const char index_name[] = "resindex.idx";
    char index[WT_FS_MAX_PATH];
    void *manager = *reinterpret_cast<void **>(SEAM_FileManager_singleton);
    if (!manager || !wt_fs_join(index, sizeof(index), pack->directory, index_name)) {
        return 0;
    }
    /* the index identifies the mounted package, including packs supplied by the update */
    const char *resolved =
        reinterpret_cast<const char *(*)(void *, const char *)>(SEAM_FileManager_resolvePathAlias)(manager, index);
    if (!resolved) {
        return 0;
    }
    u32 length = text_len(resolved);
    if (length <= sizeof(index_name) || length >= capacity ||
        !streq(resolved + length - sizeof(index_name) + 1, index_name) ||
        resolved[length - sizeof(index_name)] != '/') {
        return 0;
    }
    cp(directory, resolved, length - sizeof(index_name) + 1);
    directory[length - sizeof(index_name) + 1] = 0;
    return 1;
}

int host_pack_source_key(const char *directory, const PackIdentity *identity, u64 bytes, u8 digest[32]) {
    enum { INDEX_LIMIT = 1024 * 1024, SOURCE_KEY_REVISION = 1 };
    char path[WT_FS_MAX_PATH];
    WtFsFile file = {};
    if (!wt_fs_join(path, sizeof(path), directory, "resindex.idx") || !wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long size;
    int success = wt_fs_get_file_size(&file, &size) && size >= sizeof(u32) && size <= INDEX_LIMIT;
    Sha256Context sha;
    sha256_init(&sha);
    const u32 revision = SOURCE_KEY_REVISION;
    /* Built-in ROM packs are immutable versioned inputs, the index identifies their installed inventory */
    sha256_update(&sha, &revision, sizeof(revision));
    sha256_update(&sha, directory, text_len(directory) + 1);
    sha256_update(&sha, identity->uuid, text_len(identity->uuid) + 1);
    sha256_update(&sha, identity->version, text_len(identity->version) + 1);
    sha256_update(&sha, &bytes, sizeof(bytes));
    u8 buffer[2048];
    for (u32 offset = 0; success && offset < static_cast<u32>(size);) {
        u32 count = size - offset, read;
        if (count > sizeof(buffer)) {
            count = sizeof(buffer);
        }
        success = wt_fs_read(&file, offset, buffer, count, &read) && read == count;
        if (success) {
            sha256_update(&sha, buffer, count);
        }
        offset += count;
    }
    wt_fs_close_file(&file);
    if (success) {
        sha256_final(&sha, digest);
    }
    return success;
}
