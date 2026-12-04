#include <cstdlib>
#include "../../../../shared/keyboard/heliboard/heliboard_storage.h"
#include "world_transfer/world_transfer_fs.h"
#include "resourcepack/conversion/pack_input_file.h"

enum { HISTORY_WRITE_BUFFER = 16 * 1024 };

struct HeliBoardWriteStream {
    WtFsFile file;
    unsigned position;
    unsigned buffered;
    int failed;
    u8 buffer[HISTORY_WRITE_BUFFER];
};

int heliboard_storage_read(const char *path, void **bytes, unsigned *size) {
    *bytes = nullptr;
    *size = 0;
    PackInputFile file = {};
    if (!pack_input_file_open(path, &file)) {
        return 0;
    }
    u32 length = 0;
    u32 read = 0;
    void *data = nullptr;
    if (pack_input_file_size(&file, &length) && length && length <= HELIBOARD_HISTORY_FILE_LIMIT) {
        data = malloc(length);
    }
    int ok = data && pack_input_file_read(&file, 0, data, length, &read) && read == length;
    pack_input_file_close(&file);
    if (!ok) {
        free(data);
        return -1;
    }
    *bytes = data;
    *size = length;
    return 1;
}

HeliBoardWriteStream *heliboard_storage_open(const char *path) {
    HeliBoardWriteStream *stream = static_cast<HeliBoardWriteStream *>(calloc(1, sizeof(*stream)));
    if (!stream) {
        return nullptr;
    }
    if (!wt_fs_create_file(path, 0) || !wt_fs_open_file(path, 1, &stream->file)) {
        free(stream);
        return nullptr;
    }
    return stream;
}

static int flush(HeliBoardWriteStream *stream) {
    u32 written = 0;
    if (!stream->failed && stream->buffered) {
        stream->failed =
            !wt_fs_write_unflushed(&stream->file, stream->position, stream->buffer, stream->buffered, &written) ||
            written != stream->buffered;
        if (!stream->failed) {
            stream->position += written;
            stream->buffered = 0;
        }
    }
    return !stream->failed;
}

int heliboard_storage_write(HeliBoardWriteStream *stream, const void *bytes, unsigned size) {
    if (!stream || stream->failed || (size && !bytes) ||
        size > HELIBOARD_HISTORY_FILE_LIMIT - stream->position - stream->buffered) {
        if (stream) {
            stream->failed = 1;
        }
        return 0;
    }
    const u8 *source = static_cast<const u8 *>(bytes);
    while (size) {
        unsigned count = HISTORY_WRITE_BUFFER - stream->buffered;
        if (count > size) {
            count = size;
        }
        cp(stream->buffer + stream->buffered, source, count);
        stream->buffered += count;
        source += count;
        size -= count;
        if (stream->buffered == HISTORY_WRITE_BUFFER && !flush(stream)) {
            return 0;
        }
    }
    return 1;
}

int heliboard_storage_close(HeliBoardWriteStream *stream) {
    if (!stream) {
        return 0;
    }
    int ok = flush(stream) && wt_fs_flush(&stream->file);
    wt_fs_close_file(&stream->file);
    free(stream);
    return ok;
}

int heliboard_storage_prepare(const char *temporary) {
    if (wt_fs_exists(temporary, nullptr) && !wt_fs_delete_tree(temporary)) {
        return 0;
    }
    return wt_fs_mkdirs(temporary);
}

int heliboard_storage_commit(const char *temporary, const char *destination) {
    char previous[WT_FS_MAX_PATH];
    if (!wt_fs_copy_text(previous, sizeof(previous), destination) ||
        !append_text_checked(previous, sizeof(previous), ".old")) {
        return 0;
    }
    int existing = wt_fs_exists(destination, nullptr);
    if (wt_fs_exists(previous, nullptr)) {
        if (!existing) {
            if (!wt_fs_rename(previous, destination)) {
                return 0;
            }
            existing = 1;
        } else if (!wt_fs_delete_tree(previous)) {
            return 0;
        }
    }
    if (existing && !wt_fs_rename(destination, previous)) {
        return 0;
    }
    if (!wt_fs_rename(temporary, destination)) {
        if (existing) {
            wt_fs_rename(previous, destination);
        }
        return 0;
    }
    if (existing) {
        wt_fs_delete_tree(previous);
    }
    return 1;
}

int heliboard_storage_recover(const char *directory) {
    if (wt_fs_exists(directory, nullptr)) {
        return 1;
    }
    char previous[WT_FS_MAX_PATH];
    if (!wt_fs_copy_text(previous, sizeof(previous), directory) ||
        !append_text_checked(previous, sizeof(previous), ".old")) {
        return 0;
    }
    return !wt_fs_exists(previous, nullptr) || wt_fs_rename(previous, directory);
}
