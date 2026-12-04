#ifndef NUMC3DS_PACK_FILE_DOWNLOADER_H
#define NUMC3DS_PACK_FILE_DOWNLOADER_H

#include "pack_cache.h"

struct PackFileDownloader;
using PackChunkRequestFn = int (*)(void *context, const char *uuid, u32 index);

PackFileDownloader *pack_file_download_begin(const char *uuid, const char *version, u32 size, u32 chunk_size,
                                             u32 chunk_count, const u8 checksum[32], PackChunkRequestFn request,
                                             void *context, const u8 *key, u32 key_length);
int pack_file_download_chunk(PackFileDownloader *download, u32 index, u64 progress, const void *bytes, u32 length);
int pack_file_download_update(PackFileDownloader *download, u32 now);
const char *pack_file_download_path(const PackFileDownloader *download);
u32 pack_file_download_received(const PackFileDownloader *download);
int pack_file_download_preparing(const PackFileDownloader *download);
void pack_file_download_cancel(PackFileDownloader *download);

#endif
