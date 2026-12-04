#include "../pack_storage_cache.h"
#include "pack_chunk_queue.h"
#include "pack_file_downloader.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { DOWNLOAD_CHUNK_LIMIT = 1024 * 1024 };

struct PackFileDownloader {
    PackChunkQueue *queue;
    char uuid[64];
    char version[64];
    char archive[WT_FS_MAX_PATH];
    char converted[PACK_CACHE_PATH_BYTES];
    u8 checksum[32];
    u8 key[64];
    u32 key_length;
    WtFsFile file;
    PackCacheJob *conversion;
    PackChunkRequestFn request;
    void *context;
    u32 size;
    u32 chunk_size;
    u32 chunk_count;

    int complete;
};

static int archive_path(PackFileDownloader *download) {
    char directory[PACK_CACHE_PATH_BYTES] = {};
    /* use the same digest path as conversion, the archive sits beside the converted directory and is removed
       on completion or cancellation */
    pack_cache_find(download->uuid, download->version, download->checksum, directory);
    u32 length = text_len(directory);
    if (!length || length + 5 >= sizeof(download->archive)) {
        return 0;
    }
    cp(download->archive, directory, length);
    cp(download->archive + length, ".zip", 5);
    return wt_fs_mkdirs(pack_storage_cache_root(PACK_STORAGE_DOWNLOADS));
}

PackFileDownloader *pack_file_download_begin(const char *uuid, const char *version, u32 size, u32 chunk_size,
                                             u32 chunk_count, const u8 checksum[32], PackChunkRequestFn request,
                                             void *context, const u8 *key, u32 key_length) {
    if (!uuid || !uuid[0] || !version || !version[0] || !checksum || !request || !size || size > 0x7FFFFFFFu ||
        !chunk_size || chunk_size > DOWNLOAD_CHUNK_LIMIT || !chunk_count ||
        chunk_count != (size - 1) / chunk_size + 1 || key_length > 64 || (key_length && !key) || !wt_fs_mount_sdmc()) {
        return nullptr;
    }
    PackFileDownloader *download;
    download = static_cast<PackFileDownloader *>(s->host.heap_alloc(sizeof(*download)));
    if (!download) {
        return nullptr;
    }
    zero(download, sizeof(*download));
    if (!wt_fs_copy_text(download->uuid, sizeof(download->uuid), uuid) ||
        !wt_fs_copy_text(download->version, sizeof(download->version), version)) {
        pack_file_download_cancel(download);
        return nullptr;
    }
    cp(download->checksum, checksum, 32);
    if (key_length) {
        cp(download->key, key, key_length);
    }
    download->key_length = key_length;
    download->size = size;
    download->chunk_size = chunk_size;
    download->chunk_count = chunk_count;
    download->request = request;
    download->context = context;
    if (pack_cache_find(uuid, version, checksum, download->converted)) {
        download->complete = 1;
        return download;
    }
    if (!archive_path(download)) {
        pack_file_download_cancel(download);
        return nullptr;
    }
    long long free_bytes;
    int capacity = wt_fs_get_free_bytes(download->archive, &free_bytes);
    if (capacity == WT_FS_CAPACITY_ERROR || (capacity == WT_FS_CAPACITY_AVAILABLE && free_bytes < size) ||
        !wt_fs_delete_tree(download->archive) || !wt_fs_create_file(download->archive, size) ||
        !wt_fs_open_file(download->archive, 1, &download->file)) {
        pack_file_download_cancel(download);
        return nullptr;
    }
    download->queue = pack_chunk_queue_begin(&download->file, size, chunk_size, chunk_count,
                                             reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)());
    if (!download->queue) {
        pack_file_download_cancel(download);
        return nullptr;
    }
    return download;
}

static int request_chunk(void *context, u32 index) {
    PackFileDownloader *download = static_cast<PackFileDownloader *>(context);
    return download->request(download->context, download->uuid, index);
}

int pack_file_download_chunk(PackFileDownloader *download, u32 index, u64 progress, const void *bytes, u32 length) {
    return download && pack_chunk_queue_accept(download->queue, index, progress, bytes, length);
}

int pack_file_download_update(PackFileDownloader *download, u32 now) {
    int result;
    if (!download) {
        return -1;
    }
    if (download->complete) {
        return 1;
    }
    if (!download->conversion) {
        result = pack_chunk_queue_step(download->queue, now, request_chunk, download);
        if (result <= 0) {
            return result;
        }
        download->conversion = pack_cache_begin(download->archive, download->uuid, download->version,
                                                download->checksum, download->key, download->key_length);
        if (!download->conversion) {
            return -1;
        }
    }
    if (download->conversion) {
        for (u32 step = 0; step < 64; step++) {
            result = pack_cache_step(download->conversion);
            if (result || static_cast<u32>(reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - now) >= 8) {
                break;
            }
        }
        if (result <= 0) {
            return result;
        }
        if (!wt_fs_copy_text(download->converted, sizeof(download->converted), pack_cache_path(download->conversion))) {
            return -1;
        }
        pack_cache_close(download->conversion);
        download->conversion = nullptr;
        if (wt_fs_delete_file(download->archive)) {
            download->archive[0] = 0;
        }
        download->complete = 1;
        return 1;
    }
    return 0;
}

const char *pack_file_download_path(const PackFileDownloader *download) {
    return download && download->complete ? download->converted : nullptr;
}

u32 pack_file_download_received(const PackFileDownloader *download) {
    if (download) {
        if (download->complete) {
            return download->size;
        } else {
            return pack_chunk_queue_received(download->queue);
        }
    } else {
        return 0;
    }
}

int pack_file_download_preparing(const PackFileDownloader *download) {
    return download && !download->complete && pack_chunk_queue_received(download->queue) == download->size;
}

void pack_file_download_cancel(PackFileDownloader *download) {
    if (download) {
        pack_chunk_queue_close(download->queue);
        if (download->file.handle) {
            wt_fs_close_file(&download->file);
        }
        pack_cache_close(download->conversion);
        if (download->archive[0]) {
            wt_fs_delete_file(download->archive);
        }
        zero(download->key, sizeof(download->key));
        s->host.heap_free(download);
    }
}
