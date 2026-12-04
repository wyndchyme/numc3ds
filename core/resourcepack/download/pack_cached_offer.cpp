#include "pack_cache.h"
#include "../conversion/pack_json.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../state.h"
#include "../pack_storage_cache.h"

int pack_cache_find_offer(const char *uuid, const char *version, char path[PACK_CACHE_PATH_BYTES]) {
    const char *root = pack_storage_cache_root(PACK_STORAGE_DOWNLOADS);
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int found = 0;
    if (!uuid || !version || !path || !wt_fs_mount_sdmc() || !wt_fs_open_directory(root, &directory)) {
        return 0;
    }
    int count;
    while (!found && wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count) && count > 0) {
        for (int index = 0; index < count && !found; index++) {
            char name[65];
            char manifest[WT_FS_MAX_PATH];
            NativeJsonValue json;
            if (!wt_fs_entry_is_directory(&entries[index]) ||
                !wt_fs_entry_name_utf8(&entries[index], name, sizeof(name)) || text_len(name) != 64 ||
                !wt_fs_join(path, PACK_CACHE_PATH_BYTES, root, name) || !pack_cache_ready_directory(path, name) ||
                !wt_fs_join(manifest, sizeof(manifest), path, "pack_manifest.json") ||
                !pack_json_read(manifest, &json)) {
                continue;
            }
            void *header = pack_json_member(&json, "header");
            const char *id = pack_json_string(pack_json_member(header, "pack_id"));
            const char *revision = pack_json_string(pack_json_member(header, "packs_version"));
            found = id && revision && streq(id, uuid) && streq(revision, version);
            pack_json_release(&json);
        }
    }
    wt_fs_close_directory(&directory);
    if (!found) {
        path[0] = 0;
    }
    return found;
}
