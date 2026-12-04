#include "pack_store_internal.h"

int pack_store_index_recover(const char *root) {
    char path[WT_FS_MAX_PATH], backup[WT_FS_MAX_PATH];
    if (!pack_store_data_name(path, root, PACK_STORE_INDEX) ||
        !pack_store_data_name(backup, root, PACK_STORE_INDEX_BACKUP)) {
        return 0;
    }
    return wt_fs_file_exists(path) || !wt_fs_file_exists(backup) || wt_fs_rename(backup, path);
}

int pack_store_index_write(const char *root, const void *bytes, u32 length) {
    char path[WT_FS_MAX_PATH], pending[WT_FS_MAX_PATH], backup[WT_FS_MAX_PATH];
    WtFsFile file = {};
    u32 written = 0;
    if (!pack_store_data_name(path, root, PACK_STORE_INDEX) ||
        !pack_store_data_name(pending, root, PACK_STORE_INDEX_PENDING) ||
        !pack_store_data_name(backup, root, PACK_STORE_INDEX_BACKUP) || !pack_store_index_recover(root)) {
        return 0;
    }
    if ((wt_fs_file_exists(pending) && !wt_fs_delete_file(pending)) ||
        (wt_fs_file_exists(backup) && !wt_fs_delete_file(backup))) {
        return 0;
    }
    int ok = wt_fs_create_file(pending, length) && wt_fs_open_file(pending, 1, &file) &&
             wt_fs_write(&file, 0, bytes, length, &written) && written == length;
    wt_fs_close_file(&file);
    if (!ok) {
        (void)wt_fs_delete_file(pending);
        return 0;
    }
    /* CTR FS rename can't overwrite a destination, so keep the last flushed index until publication succeeds and
       recover it on the next load if interrupted */
    int existed = wt_fs_file_exists(path);
    if (existed && !wt_fs_rename(path, backup)) {
        return 0;
    }
    if (!wt_fs_rename(pending, path)) {
        if (existed) {
            (void)wt_fs_rename(backup, path);
        }
        return 0;
    }
    if (existed) {
        (void)wt_fs_delete_file(backup);
    }
    return 1;
}
