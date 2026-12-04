#include "pack_prepared_cache.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../download/pack_crc32.h"

enum { CACHE_MAGIC = 0x43504D4E, CACHE_REVISION = 1, CACHE_LIMIT = 5 * 1024 * 1024 };

static const char cache_name[] = ".numc3ds-native.bin";
struct PreparedHeader {
    u32 magic, revision, length, count, files_size, checksum;
    u64 bytes;
    u8 key[32], digest[32];
};
static_assert(sizeof(PreparedHeader) == 96);

int pack_prepared_cache_key(const char *directory, const char *uuid, const char *version, u32 revision, u8 key[32]) {
    static const char *const manifests[] = {"manifest.json", "pack_manifest.json"};
    Sha256Context sha;
    sha256_init(&sha);
    sha256_update(&sha, &revision, sizeof(revision));
    sha256_update(&sha, uuid, text_len(uuid) + 1);
    sha256_update(&sha, version, text_len(version) + 1);
    u8 buffer[1024];
    int present = 0;
    for (u32 i = 0; i < 2; i++) {
        char path[WT_FS_MAX_PATH];
        WtFsFile file = {};
        if (!wt_fs_join(path, sizeof(path), directory, manifests[i])) {
            return 0;
        }
        int exists = wt_fs_open_file(path, 0, &file);
        sha256_update(&sha, &exists, sizeof(exists));
        if (!exists) {
            continue;
        }
        long long length;
        int valid = wt_fs_get_file_size(&file, &length) && length > 0 && length <= 65536;
        if (valid) {
            sha256_update(&sha, &length, sizeof(length));
        }
        for (u32 offset = 0; valid && offset < static_cast<u32>(length);) {
            u32 count = length - offset;
            if (count > sizeof(buffer)) {
                count = sizeof(buffer);
            }
            u32 read;
            valid = wt_fs_read(&file, offset, buffer, count, &read) && read == count;
            if (valid) {
                sha256_update(&sha, buffer, count);
            }
            offset += count;
        }
        wt_fs_close_file(&file);
        if (!valid) {
            return 0;
        }
        present++;
    }
    if (!present) {
        return 0;
    }
    sha256_final(&sha, key);
    return 1;
}

static int read_exact(WtFsFile *file, u32 offset, void *bytes, u32 size) {
    u32 read;
    return wt_fs_read(file, offset, bytes, size, &read) && read == size;
}

int pack_prepared_cache_read(const char *directory, const u8 key[32], u8 digest[32], PackNativeInventory *inventory) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file = {};
    if (!wt_fs_join(path, sizeof(path), directory, cache_name) || !wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long length;
    PreparedHeader header = {};
    int valid = wt_fs_get_file_size(&file, &length) && length >= sizeof(header) && length <= CACHE_LIMIT &&
                read_exact(&file, 0, &header, sizeof(header));
    valid = valid && header.magic == CACHE_MAGIC && header.revision == CACHE_REVISION && header.length == length &&
            header.count > 1 && header.count <= 8193 && header.bytes >= static_cast<u64>(length) &&
            header.files_size >= sizeof(u32) && header.files_size <= static_cast<u32>(length) - sizeof(header) &&
            sizeof(header) + header.count * sizeof(u32) + header.files_size == length &&
            !__builtin_memcmp(key, header.key, 32);
    PackNativeInventory restored = {};
    if (valid) {
        u32 hashes_size = header.count * sizeof(u32);
        restored.hashes = static_cast<u32 *>(s->host.heap_alloc(hashes_size));
        restored.files = static_cast<PackFileDigests *>(s->host.heap_alloc(header.files_size));
        valid = restored.hashes && restored.files && read_exact(&file, sizeof(header), restored.hashes, hashes_size) &&
                read_exact(&file, sizeof(header) + hashes_size, restored.files, header.files_size);
        if (valid) {
            u32 expected = header.checksum;
            header.checksum = 0;
            u32 checksum = pack_crc32_update(~0u, reinterpret_cast<const u8 *>(&header), sizeof(header));
            checksum = pack_crc32_update(checksum, reinterpret_cast<const u8 *>(restored.hashes), hashes_size);
            checksum = pack_crc32_update(checksum, reinterpret_cast<const u8 *>(restored.files), header.files_size);
            valid = (checksum ^ ~0u) == expected && pack_file_digests_validate(restored.files, header.files_size) &&
                    *reinterpret_cast<const u32 *>(restored.files) == header.count - 1;
        }
        for (u32 i = 1; valid && i < header.count; i++) {
            valid = restored.hashes[i] >= restored.hashes[i - 1];
        }
        if (valid) {
            u32 expected;
            int geometry = pack_file_digests_find(restored.files, ".numc3ds-geometry.bin", nullptr, &expected);
            long long size;
            if (geometry == 1) {
                valid = wt_fs_join(path, sizeof(path), directory, ".numc3ds-geometry.bin") &&
                        wt_fs_file_size(path, &size) && size == expected;
            }
        }
    }
    wt_fs_close_file(&file);
    if (valid) {
        restored.count = header.count;
        restored.bytes = header.bytes;
        cp(digest, header.digest, 32);
        *inventory = restored;
    } else {
        if (restored.hashes) {
            s->host.heap_free(restored.hashes);
        }
        pack_file_digests_close(restored.files);
    }
    return valid;
}

u32 pack_prepared_cache_size(const PackNativeInventory *inventory) {
    u32 bytes;
    if (!pack_file_digests_data(inventory->files, &bytes) || inventory->count > 8192) {
        return 0;
    }
    u32 total = sizeof(PreparedHeader) + (inventory->count + 1) * sizeof(u32) + bytes;
    return total <= CACHE_LIMIT ? total : 0;
}

int pack_prepared_cache_write(const char *directory, const u8 key[32], const u8 digest[32],
                              const PackNativeInventory *inventory) {
    u32 files_size;
    const void *files = pack_file_digests_data(inventory->files, &files_size);
    if (!files || !inventory->count || inventory->count > 8193) {
        return 0;
    }
    u32 length = sizeof(PreparedHeader) + inventory->count * sizeof(u32) + files_size;
    if (length > CACHE_LIMIT) {
        return 0;
    }
    PreparedHeader header = {
        CACHE_MAGIC, CACHE_REVISION, length, inventory->count, files_size, 0, inventory->bytes, {0}, {0}};
    cp(header.key, key, 32);
    cp(header.digest, digest, 32);
    u32 hashes_size = inventory->count * sizeof(u32);
    u32 checksum = pack_crc32_update(~0u, reinterpret_cast<const u8 *>(&header), sizeof(header));
    checksum = pack_crc32_update(checksum, reinterpret_cast<const u8 *>(inventory->hashes), hashes_size);
    header.checksum = pack_crc32_update(checksum, static_cast<const u8 *>(files), files_size) ^ ~0u;
    char path[WT_FS_MAX_PATH];
    WtFsFile file = {};
    u32 written;
    int success = wt_fs_join(path, sizeof(path), directory, cache_name) &&
                  (!wt_fs_exists(path, nullptr) || wt_fs_delete_file(path)) && wt_fs_create_file(path, length) &&
                  wt_fs_open_file(path, 1, &file);
    if (success) {
        success = wt_fs_write_unflushed(&file, 0, &header, sizeof(header), &written) && written == sizeof(header) &&
                  wt_fs_write_unflushed(&file, sizeof(header), inventory->hashes, hashes_size, &written) &&
                  written == hashes_size &&
                  wt_fs_write_unflushed(&file, sizeof(header) + hashes_size, files, files_size, &written) &&
                  written == files_size && wt_fs_flush(&file);
    }
    wt_fs_close_file(&file);
    return success;
}
