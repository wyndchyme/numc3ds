#include "pack_fingerprint_cache.h"
#include "../pack_storage_cache.h"
#include "../../world_transfer/world_transfer_fs.h"

static int cache_path(const u8 key[32], char *path) {
    static const char digits[] = "0123456789abcdef";
    char name[65];
    for (u32 index = 0; index < 32; index++) {
        name[index * 2] = digits[key[index] >> 4];
        name[index * 2 + 1] = digits[key[index] & 15];
    }
    name[64] = 0;
    return wt_fs_join(path, WT_FS_MAX_PATH, pack_storage_cache_root(PACK_STORAGE_FINGERPRINTS), name);
}

int pack_fingerprint_cache_read(const u8 key[32], PackFingerprintRecord *record) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file;
    zero(record, sizeof(*record));
    if (!cache_path(key, path) || !wt_fs_mount_sdmc() || !wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    long long size;
    u32 read;
    int valid = wt_fs_get_file_size(&file, &size) && size == sizeof(*record) &&
                wt_fs_read(&file, 0, record, sizeof(*record), &read) && read == sizeof(*record);
    wt_fs_close_file(&file);
    if (!valid || record->revision != 6 || !record->layer_count || record->layer_count >= PACK_STACK_MAX_LAYERS ||
        !record->geometry_count || record->geometry_count > PACK_STACK_MAX_LAYERS) {
        return 0;
    }
    for (u32 index = 0; index < record->geometry_count; index++) {
        if (record->geometry_layers[index] > record->layer_count) {
            return 0;
        }
    }
    return 1;
}

void pack_fingerprint_cache_write(const u8 key[32], PackFingerprintRecord *record) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file;
    u32 written;
    record->revision = 6;
    if (cache_path(key, path) && wt_fs_mkdirs(pack_storage_cache_root(PACK_STORAGE_FINGERPRINTS)) &&
        (!wt_fs_exists(path, nullptr) || wt_fs_delete_file(path)) && wt_fs_create_file(path, sizeof(*record)) &&
        wt_fs_open_file(path, 1, &file)) {
        int success = wt_fs_write(&file, 0, record, sizeof(*record), &written) && written == sizeof(*record);
        wt_fs_close_file(&file);
        if (!success) {
            wt_fs_delete_file(path);
        }
    }
}
