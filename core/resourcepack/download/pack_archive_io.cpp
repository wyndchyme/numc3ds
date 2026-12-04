#include "pack_archive_io.h"

int pack_archive_io_begin(PackArchiveIo *io, WtFsFile *file, u32 size, const char *root) {
    zero(io, sizeof(*io));
    io->file = file;
    io->size = size;
    return wt_fs_copy_text(io->root, sizeof(io->root), root) && wt_fs_mkdirs(root);
}

int pack_archive_io_read(PackArchiveIo *io, u32 offset, void *out, u32 length) {
    if (offset > io->size || length > io->size - offset) {
        return 0;
    }
    PackArchiveReadWindow *window = offset >= io->directory_offset ? &io->metadata : &io->contents;
    u8 *destination = static_cast<u8 *>(out);
    while (length) {
        if (!window->length || offset < window->offset || offset - window->offset >= window->length) {
            u32 start = offset & ~(PACK_ARCHIVE_READ_BYTES - 1u);
            u32 count = io->size - start;
            if (count > PACK_ARCHIVE_READ_BYTES) {
                count = PACK_ARCHIVE_READ_BYTES;
            }
            u32 read;
            if (!wt_fs_read(io->file, start, window->bytes, count, &read) || read != count) {
                return 0;
            }
            io->reads++;
            window->offset = start;
            window->length = count;
        }
        u32 count = window->length - (offset - window->offset);
        if (count > length) {
            count = length;
        }
        cp(destination, window->bytes + offset - window->offset, count);
        destination += count;
        offset += count;
        length -= count;
    }
    return 1;
}

static int directory(PackArchiveIo *io, const char *path) {
    for (u32 i = 0; i < io->directory_count; i++) {
        if (streq(io->directories[i], path)) {
            return 1;
        }
    }
    if (!wt_fs_create_directory(path)) {
        int is_directory = 0;
        if (!wt_fs_exists(path, &is_directory) || !is_directory) {
            return 0;
        }
    }
    u32 slot = io->next_directory++ % PACK_ARCHIVE_DIRECTORY_SLOTS;
    if (io->directory_count < PACK_ARCHIVE_DIRECTORY_SLOTS) {
        io->directory_count++;
    }
    return wt_fs_copy_text(io->directories[slot], sizeof(io->directories[slot]), path);
}

int pack_archive_io_mkdirs(PackArchiveIo *io, const char *path) {
    u32 root = text_len(io->root);
    u32 length = text_len(path);
    char part[WT_FS_MAX_PATH];
    if (length < root || __builtin_memcmp(path, io->root, root) || (length > root && path[root] != '/') ||
        !wt_fs_copy_text(part, sizeof(part), path)) {
        return 0;
    }
    if (length == root) {
        return 1;
    }
    for (u32 i = root + 1; i <= length; i++) {
        if (i != length && part[i] != '/') {
            continue;
        }
        char saved = part[i];
        part[i] = 0;
        int success = directory(io, part);
        part[i] = saved;
        if (!success) {
            return 0;
        }
    }
    return 1;
}
