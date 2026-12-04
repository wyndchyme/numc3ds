#ifndef NUMC3DS_PACK_ARCHIVE_IO_H
#define NUMC3DS_PACK_ARCHIVE_IO_H
#include "../../world_transfer/world_transfer_fs.h"

enum { PACK_ARCHIVE_READ_BYTES = 65536, PACK_ARCHIVE_DIRECTORY_SLOTS = 64 };
struct PackArchiveReadWindow {
    u32 offset, length;
    u8 bytes[PACK_ARCHIVE_READ_BYTES];
};
struct PackArchiveIo {
    WtFsFile *file;
    u32 size, directory_offset, reads, directory_count, next_directory;
    char root[WT_FS_MAX_PATH];
    PackArchiveReadWindow metadata, contents;
    char directories[PACK_ARCHIVE_DIRECTORY_SLOTS][WT_FS_MAX_PATH];
};

int pack_archive_io_begin(PackArchiveIo *io, WtFsFile *file, u32 size, const char *root);
int pack_archive_io_read(PackArchiveIo *io, u32 offset, void *out, u32 length);
int pack_archive_io_mkdirs(PackArchiveIo *io, const char *path);
#endif
