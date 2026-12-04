#include "zip_format.h"
#include <cstddef>
#include "../../../diagnostics/resourcepack/download_trace.h"
#include "pack_archive.h"
#include "pack_crc32.h"
#include "pack_archive_io.h"
#include "../storage/pack_store.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/progress_trace.h"
#include "../../../diagnostics/pack_archive_trace.h"

enum { ARCHIVE_BUFFER_BYTES = 16384 };

/* CTR-SDK z_stream is fourteen 32-bit words on ARM, matching the game's 0x38-byte size check */
struct PackInflateStream {
    const u8 *next_input;
    u32 input_available;
    u32 input_total;
    u8 *next_output;
    u32 output_available;
    u32 output_total;
    const char *message;
    void *internal_state;
    void *(*allocate)(void *, u32, u32);
    void (*release)(void *, void *);
    void *context;
    int data_type;
    u32 checksum;
    u32 reserved;
};

struct PackArchive {
    PackArchiveIo io;
    PackArchiveTrace timing;
    PackStore *store;
    int entry_open;
    WtFsFile source;
    WtFsFile output;
    char destination[WT_FS_MAX_PATH];
    char entry_path[WT_FS_MAX_PATH];
    u32 source_size;
    u32 directory_offset;
    u32 directory_start;
    u32 directory_end;
    u64 extracted_size;
    u64 free_bytes;
    int capacity_known;
    u32 remaining_entries;
    u32 total_entries, last_report;
    u32 input_offset;
    u32 input_remaining;
    u32 output_size;
    u32 output_written;
    u32 expected_crc;
    u32 crc;
    int method;
    int inflate_open;
    PackInflateStream stream;
    u8 input[ARCHIVE_BUFFER_BYTES];
    u8 decoded[ARCHIVE_BUFFER_BYTES];
};

static u32 read_u16(const u8 *bytes) {
    return bytes[0] | (static_cast<u32>(bytes[1]) << 8);
}

static u32 read_u32(const u8 *bytes) {
    return read_u16(bytes) | (read_u16(bytes + 2) << 16);
}

static int read_exact(PackArchive *archive, u32 offset, void *buffer, u32 length) {
    u32 started = diagnostic_clock_milliseconds();
    int result = pack_archive_io_read(&archive->io, offset, buffer, length);
    pack_archive_trace_end(&archive->timing, PACK_IO_READ, started);
    return result;
}

static void *inflate_allocate(void *, u32 count, u32 length) {
    if (!count || !length || count > 0xFFFFFFFFu / length) {
        return nullptr;
    }
    void *memory = s->host.heap_alloc(count * length);
    if (memory) {
        zero(memory, count * length);
    }
    return memory;
}

static void inflate_release(void *, void *memory) {
    if (memory) {
        s->host.heap_free(memory);
    }
}

static void close_entry(PackArchive *archive) {
    archive->entry_open = 0;
    if (archive->inflate_open) {
        reinterpret_cast<int (*)(PackInflateStream *)>(SEAM_nncxZlib_inflateEnd)(&archive->stream);
        archive->inflate_open = 0;
    }
    if (archive->output.handle) {
        u32 started = diagnostic_clock_milliseconds();
        wt_fs_close_file(&archive->output);
        pack_archive_trace_end(&archive->timing, PACK_IO_CLOSE, started);
        archive->output.handle = nullptr;
    }
}

PackArchive *pack_archive_open(const char *archive_path, const char *destination) {
    int found = 0;
    long long source_size;
    if (!wt_fs_file_size(archive_path, &source_size) || source_size < static_cast<long long>(sizeof(ZipEndHeader)) ||
        source_size > 0x7FFFFFFFLL) {
        return nullptr;
    }
    PackArchive *archive;
    archive = static_cast<PackArchive *>(s->host.heap_alloc(sizeof(*archive)));
    if (!archive) {
        return nullptr;
    }
    zero(archive, sizeof(*archive));
    archive->source_size = source_size;
    long long free_bytes;
    int capacity = wt_fs_get_free_bytes(destination, &free_bytes);
    if (capacity == WT_FS_CAPACITY_ERROR || (capacity == WT_FS_CAPACITY_AVAILABLE && free_bytes <= 0)) {
        pack_archive_close(archive);
        return nullptr;
    }
    archive->free_bytes = free_bytes;
    archive->capacity_known = capacity == WT_FS_CAPACITY_AVAILABLE;
    if (!wt_fs_copy_text(archive->destination, sizeof(archive->destination), destination) ||
        !wt_fs_open_file(archive_path, 0, &archive->source) ||
        !pack_archive_io_begin(&archive->io, &archive->source, archive->source_size, destination)) {
        pack_archive_close(archive);
        return nullptr;
    }
    u32 tail_size = archive->source_size < ZIP_COMMENT_LIMIT + sizeof(ZipEndHeader)
                        ? archive->source_size
                        : ZIP_COMMENT_LIMIT + sizeof(ZipEndHeader);
    u8 *tail = static_cast<u8 *>(s->host.heap_alloc(tail_size));
    if (!tail || !read_exact(archive, archive->source_size - tail_size, tail, tail_size)) {
        if (tail) {
            s->host.heap_free(tail);
        }
        pack_archive_close(archive);
        return nullptr;
    }
    for (u32 offset = tail_size - sizeof(ZipEndHeader);; offset--) {
        if (read_u32(tail + offset) == ZIP_END_SIGNATURE &&
            read_u16(tail + offset + offsetof(ZipEndHeader, comment_length)) ==
                tail_size - offset - sizeof(ZipEndHeader)) {
            u32 directory_size = read_u32(tail + offset + offsetof(ZipEndHeader, directory_size));
            archive->directory_offset = read_u32(tail + offset + offsetof(ZipEndHeader, directory_offset));
            archive->remaining_entries = read_u16(tail + offset + offsetof(ZipEndHeader, entries));
            found = read_u16(tail + offset + offsetof(ZipEndHeader, disk)) == 0 &&
                    read_u16(tail + offset + offsetof(ZipEndHeader, directory_disk)) == 0 &&
                    read_u16(tail + offset + offsetof(ZipEndHeader, disk_entries)) == archive->remaining_entries &&
                    archive->directory_offset <= archive->source_size &&
                    directory_size <= archive->source_size - archive->directory_offset &&
                    archive->directory_offset + directory_size <= archive->source_size - tail_size + offset;
            archive->directory_end = archive->directory_offset + directory_size;
            archive->directory_start = archive->directory_offset;
            break;
        }
        if (!offset) {
            break;
        }
    }
    s->host.heap_free(tail);
    if (!found || !archive->remaining_entries || archive->remaining_entries == 65535) {
        pack_archive_close(archive);
        return nullptr;
    }
    archive->io.directory_offset = archive->directory_start;
    archive->total_entries = archive->remaining_entries;
    if (pack_store_applies(destination)) {
        u32 offset = archive->directory_start;
        u32 total = 0;
        for (u32 i = 0; i < archive->total_entries; i++) {
            u8 header[sizeof(ZipCentralHeader)];
            if (offset > archive->directory_end || archive->directory_end - offset < sizeof(header) ||
                !read_exact(archive, offset, header, sizeof(header)) || read_u32(header) != ZIP_CENTRAL_SIGNATURE) {
                pack_archive_close(archive);
                return nullptr;
            }
            u32 size = read_u32(header + offsetof(ZipCentralHeader, size)),
                length = sizeof(ZipCentralHeader) + read_u16(header + offsetof(ZipCentralHeader, name_length)) +
                         read_u16(header + offsetof(ZipCentralHeader, extra_length)) +
                         read_u16(header + offsetof(ZipCentralHeader, comment_length));
            if (length > archive->directory_end - offset || size > 0x7FFFFFFFu - total) {
                pack_archive_close(archive);
                return nullptr;
            }
            offset += length;
            total += size;
        }
        if (offset != archive->directory_end || !(archive->store = pack_store_begin(destination, total))) {
            pack_archive_close(archive);
            return nullptr;
        }
    }
    return archive;
}

static int begin_entry(PackArchive *archive) {
    u8 header[sizeof(ZipCentralHeader)];
    u8 local[sizeof(ZipLocalHeader)];
    char relative[WT_FS_MAX_PATH];
    char destination[WT_FS_MAX_PATH];
    char parent[WT_FS_MAX_PATH];
    u8 local_name[WT_FS_MAX_PATH];
    if (archive->directory_offset > archive->directory_end ||
        archive->directory_end - archive->directory_offset < sizeof(header) ||
        !read_exact(archive, archive->directory_offset, header, sizeof(header)) ||
        read_u32(header) != ZIP_CENTRAL_SIGNATURE) {
        return -1;
    }
    u32 name_length;
    name_length = read_u16(header + offsetof(ZipCentralHeader, name_length));
    u32 entry_length = sizeof(header) + name_length + read_u16(header + offsetof(ZipCentralHeader, extra_length)) +
                       read_u16(header + offsetof(ZipCentralHeader, comment_length));
    u32 unix_mode = read_u32(header + offsetof(ZipCentralHeader, external_attributes)) >> 16;
    if (!name_length || name_length >= sizeof(relative) ||
        entry_length > archive->directory_end - archive->directory_offset ||
        read_u16(header + offsetof(ZipCentralHeader, disk)) != 0 ||
        (read_u16(header + offsetof(ZipCentralHeader, flags)) & (ZIP_FLAG_ENCRYPTED | ZIP_FLAG_STRONG_ENCRYPTION)) ||
        ((unix_mode & 0170000u) != 0 && (unix_mode & 0170000u) != 0100000u && (unix_mode & 0170000u) != 0040000u) ||
        !read_exact(archive, archive->directory_offset + sizeof(header), relative, name_length)) {
        return -1;
    }
    relative[name_length] = 0;
    cp(archive->entry_path, relative, name_length + 1);
    for (u32 index = 0; index < name_length; index++) {
        if (!relative[index]) {
            return -1;
        }
        if (relative[index] == '\\') {
            relative[index] = '/';
        }
    }
    int is_directory = relative[name_length - 1] == '/';
    if (is_directory) {
        relative[name_length - 1] = 0;
    }
    if (!wt_fs_validate_relative(relative) || !pack_store_valid_entry(relative) ||
        !wt_fs_join(destination, sizeof(destination), archive->destination, relative)) {
        return -1;
    }
    archive->directory_offset += entry_length;
    archive->remaining_entries--;
    if (is_directory) {
        return pack_archive_io_mkdirs(&archive->io, destination) ? 0 : -1;
    }
    archive->method = read_u16(header + offsetof(ZipCentralHeader, method));
    archive->expected_crc = read_u32(header + offsetof(ZipCentralHeader, crc));
    archive->input_remaining = read_u32(header + offsetof(ZipCentralHeader, compressed_size));
    archive->output_size = read_u32(header + offsetof(ZipCentralHeader, size));
    if (archive->capacity_known && archive->output_size > archive->free_bytes - archive->extracted_size) {
        return -1;
    }
    archive->extracted_size += archive->output_size;
    archive->output_written = 0;
    archive->crc = 0xFFFFFFFFu;
    u32 local_offset;
    local_offset = read_u32(header + offsetof(ZipCentralHeader, local_offset));
    if ((archive->method != ZIP_METHOD_STORED && archive->method != ZIP_METHOD_DEFLATE) ||
        archive->output_size > 0x7FFFFFFFu || local_offset > archive->source_size ||
        archive->source_size - local_offset < sizeof(local) ||
        !read_exact(archive, local_offset, local, sizeof(local)) || read_u32(local) != ZIP_LOCAL_SIGNATURE ||
        read_u16(local + offsetof(ZipLocalHeader, method)) != static_cast<u32>(archive->method) ||
        (read_u16(local + offsetof(ZipLocalHeader, flags)) & (ZIP_FLAG_ENCRYPTED | ZIP_FLAG_STRONG_ENCRYPTION)) ||
        read_u16(local + offsetof(ZipLocalHeader, name_length)) != name_length ||
        !read_exact(archive, local_offset + sizeof(local), local_name, name_length)) {
        return -1;
    }
    for (u32 index = 0; index < name_length; index++) {
        u8 character = local_name[index] == '\\' ? '/' : local_name[index];
        if (character != static_cast<u8>(relative[index])) {
            return -1;
        }
    }
    archive->input_offset = local_offset + sizeof(local) + read_u16(local + offsetof(ZipLocalHeader, name_length)) +
                            read_u16(local + offsetof(ZipLocalHeader, extra_length));
    if (archive->input_offset > archive->directory_start ||
        archive->input_remaining > archive->directory_start - archive->input_offset ||
        (archive->method == ZIP_METHOD_STORED && archive->input_remaining != archive->output_size)) {
        return -1;
    }
    if (!wt_fs_copy_text(parent, sizeof(parent), destination)) {
        return -1;
    }
    for (u32 index = text_len(parent); index; index--) {
        if (parent[index - 1] == '/') {
            parent[index - 1] = 0;
            break;
        }
    }
    u32 started = diagnostic_clock_milliseconds();
    int created = pack_archive_io_mkdirs(&archive->io, parent) &&
                  (archive->store ? pack_store_add(archive->store, relative, archive->output_size)
                                  : wt_fs_create_file(destination, archive->output_size));
    pack_archive_trace_end(&archive->timing, PACK_IO_CREATE, started);
    if (!created) {
        return -1;
    }
    started = diagnostic_clock_milliseconds();
    int opened = archive->store || wt_fs_open_file(destination, 1, &archive->output);
    pack_archive_trace_end(&archive->timing, PACK_IO_OPEN, started);
    if (!opened) {
        return -1;
    }
    archive->entry_open = 1;
    zero(&archive->stream, sizeof(archive->stream));
    archive->stream.allocate = inflate_allocate;
    archive->stream.release = inflate_release;
    if (archive->method == ZIP_METHOD_DEFLATE) {
        if (reinterpret_cast<int (*)(PackInflateStream *, int, const char *, int)>(SEAM_nncxZlib_inflateInit2)(
                &archive->stream, -15, "1.2.7.f-NINTENDO-CTR-SDK-v1", sizeof(archive->stream)) != 0) {
            return -1;
        }
        archive->inflate_open = 1;
    }
    return 0;
}

static int advance_archive(PackArchive *archive) {
    u32 produced;
    u32 written;
    int finished;
    if (!archive) {
        return -1;
    }
    if (!archive->entry_open) {
        if (!archive->remaining_entries) {
            if (archive->directory_offset != archive->directory_end) {
                return -1;
            }
            if (archive->store) {
                if (!pack_store_finish(archive->store)) {
                    return -1;
                }
                archive->store = nullptr;
            }
            return 1;
        }
        return begin_entry(archive);
    }
    if (!archive->stream.input_available && archive->input_remaining) {
        u32 count = archive->input_remaining < static_cast<int>(ARCHIVE_BUFFER_BYTES)
                        ? archive->input_remaining
                        : static_cast<int>(ARCHIVE_BUFFER_BYTES);
        if (!read_exact(archive, archive->input_offset, archive->input, count)) {
            return -1;
        }
        archive->input_offset += count;
        archive->input_remaining -= count;
        archive->stream.next_input = archive->input;
        archive->stream.input_available = count;
    }
    if (archive->method == ZIP_METHOD_DEFLATE) {
        u32 old_input = archive->stream.input_available;
        archive->stream.next_output = archive->decoded;
        archive->stream.output_available = ARCHIVE_BUFFER_BYTES;
        int result = reinterpret_cast<int (*)(PackInflateStream *, int)>(SEAM_nncxZlib_inflate)(&archive->stream, 0);
        produced = ARCHIVE_BUFFER_BYTES - archive->stream.output_available;
        finished = result == 1;
        if ((result != 0 && result != 1) || (!finished && !produced && old_input == archive->stream.input_available)) {
            return -1;
        }
    } else {
        produced = archive->stream.input_available;
        cp(archive->decoded, archive->stream.next_input, produced);
        archive->stream.input_available = 0;
        finished = !archive->input_remaining;
    }
    if (archive->output_written > archive->output_size || produced > archive->output_size - archive->output_written) {
        return -1;
    }
    archive->crc = pack_crc32_update(archive->crc, archive->decoded, produced);
    if (finished) {
        if (archive->input_remaining || archive->stream.input_available ||
            archive->output_written + produced != archive->output_size || ~archive->crc != archive->expected_crc) {
            return -1;
        }
    }
    if (produced) {
        u32 started = diagnostic_clock_milliseconds();
        int success;
        if (archive->store) {
            success = pack_store_write(archive->store, archive->decoded, produced);
            written = success ? produced : 0;
        } else {
            success = finished
                          ? wt_fs_write(&archive->output, archive->output_written, archive->decoded, produced, &written)
                          : wt_fs_write_unflushed(&archive->output, archive->output_written, archive->decoded, produced,
                                                  &written);
        }
        pack_archive_trace_end(&archive->timing, PACK_IO_WRITE, started);
        if (!success || written != produced) {
            return -1;
        }
    } else if (finished && archive->output_written && !archive->store) {
        u32 started = diagnostic_clock_milliseconds();
        int success = wt_fs_flush(&archive->output);
        pack_archive_trace_end(&archive->timing, PACK_IO_WRITE, started);
        if (!success) {
            return -1;
        }
    }
    archive->output_written += produced;
    if (finished) {
        close_entry(archive);
    }
    return 0;
}

int pack_archive_step(PackArchive *archive) {
    int result = advance_archive(archive);
    if (archive) {
        u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        if (result || static_cast<u32>(now - archive->last_report) >= 2000) {
            progress_trace("pack", "extract-entry", archive->entry_path,
                           archive->total_entries - archive->remaining_entries, archive->total_entries, result);
            pack_archive_trace_report(&archive->timing, archive->total_entries - archive->remaining_entries);
            archive->last_report = now;
        }
        if (result > 0) {
            progress_trace("pack", "extract-reads", "", archive->io.reads, archive->source_size, result);
        }
    }
    if (result < 0 && archive) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_archive_archive_failed(
                                                archive->entry_path, archive->method, archive->output_written,
                                                archive->output_size, ~archive->crc, archive->expected_crc));
    }
    return result;
}

void pack_archive_close(PackArchive *archive) {
    if (archive) {
        close_entry(archive);
        pack_store_abort(archive->store);
        if (archive->source.handle) {
            wt_fs_close_file(&archive->source);
        }
        s->host.heap_free(archive);
    }
}
