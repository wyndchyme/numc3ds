#include "zip_format.h"
#include <cstddef>
#include "pack_archive_writer.h"
#include "pack_crc32.h"
#include "../conversion/pack_native_digest.h"
#include "../conversion/pack_export_file.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../network/auth/crypto.h"
#include "../../util/string_util.h"

enum {
    ZIP_OUTPUT = 65536,
    ZIP_FILES = 65534,
    ZIP_DEPTH = 16,
    ZIP_DIRECTORY_BATCH = 16,
    ZIP_EXPORT_NAME_PREFIX = sizeof("textures/") - 1
};
struct ZipEntry {
    ZipEntry *next;
    u32 size, crc, offset;
    const char *source;
    PackExportKind kind;
    char name[];
};
struct ZipDirectory {
    WtFsDirectory handle;
    char relative[WT_FS_MAX_PATH];
    WtFsDirectoryEntry entries[ZIP_DIRECTORY_BATCH];
    int count, next;
};
struct ZipWriter {
    union {
        ZipDirectory directories[ZIP_DEPTH];
        u8 output_bytes[ZIP_OUTPUT];
    };
    ZipEntry *entries, *current;
    NativeInput *inputs;
    u32 count, offset, buffered, crc;
    WtFsFile output;
    Sha256Context hash;
};

static void put16(u8 *p, u32 v) {
    p[0] = v;
    p[1] = v >> 8;
}
static void put32(u8 *p, u32 v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}
static int flush_output(ZipWriter *zip) {
    if (!zip->buffered) {
        return 1;
    }
    u32 written;
    if (!wt_fs_write_unflushed(&zip->output, zip->offset - zip->buffered, zip->output_bytes, zip->buffered, &written) ||
        written != zip->buffered) {
        return 0;
    }
    zip->buffered = 0;
    return 1;
}
static int write_bytes(ZipWriter *zip, const void *bytes, u32 count) {
    const u8 *input = static_cast<const u8 *>(bytes);
    if (count > 0x7FFFFFFFu - zip->offset) {
        return 0;
    }
    sha256_update(&zip->hash, bytes, count);
    while (count) {
        u32 amount = ZIP_OUTPUT - zip->buffered;
        if (amount > count) {
            amount = count;
        }
        cp(zip->output_bytes + zip->buffered, input, amount);
        zip->buffered += amount;
        zip->offset += amount;
        input += amount;
        count -= amount;
        if (zip->buffered == ZIP_OUTPUT && !flush_output(zip)) {
            return 0;
        }
    }
    return 1;
}

static ZipEntry *sort_entries(ZipEntry *entries) {
    if (!entries || !entries->next) {
        return entries;
    }
    ZipEntry *middle = entries, *fast = entries->next;
    while (fast && fast->next) {
        middle = middle->next;
        fast = fast->next->next;
    }
    ZipEntry *right = middle->next;
    middle->next = nullptr;
    ZipEntry *left = sort_entries(entries);
    right = sort_entries(right);
    ZipEntry *result = nullptr, **tail = &result;
    while (left && right) {
        ZipEntry **next = text_compare(left->name, right->name) <= 0 ? &left : &right;
        *tail = *next;
        *next = (*next)->next;
        tail = &(*tail)->next;
    }
    *tail = left ? left : right;
    return result;
}

struct ExportIndex {
    ZipEntry **entries;
    u32 count, prefix;
};

static int inventory_contains(void *context, const char *relative) {
    const ExportIndex *index = static_cast<const ExportIndex *>(context);
    u32 first = 0, last = index->count;
    while (first < last) {
        u32 middle = first + (last - first) / 2;
        int order = text_compare(index->entries[middle]->source + index->prefix, relative);
        if (!order) {
            return 1;
        }
        if (order < 0) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    return 0;
}

static int project_entries(ZipWriter *zip, const char *root, int rotate_textures) {
    ExportIndex index = {.entries = {}, .count = zip->count, .prefix = text_len(root)};
    if (index.prefix && root[index.prefix - 1] != '/') {
        index.prefix++;
    }
    index.entries = static_cast<ZipEntry **>(s->host.heap_alloc(index.count * sizeof(*index.entries)));
    if (!index.entries) {
        return 0;
    }
    u32 cursor = 0;
    for (ZipEntry *entry = zip->entries; entry; entry = entry->next) {
        index.entries[cursor++] = entry;
    }
    const PackExportInventory inventory = {inventory_contains, &index, rotate_textures};
    int add_blocks =
        !rotate_textures && !inventory_contains(&index, "blocks.json") && !inventory_contains(&index, "blocks.bjson");
    int ok = 1;
    for (ZipEntry *entry = zip->entries; ok && entry; entry = entry->next) {
        char name[WT_FS_MAX_PATH], source[WT_FS_MAX_PATH];
        PackExportKind kind;
        int result =
            pack_export_file(root, entry->source + index.prefix, name, source, sizeof(name), &kind, &inventory);
        if (result < 0) {
            ok = 0;
            break;
        }
        if (!result) {
            entry->kind = PACK_EXPORT_SKIP;
            continue;
        }
        if (!copy_text_checked(entry->name, entry->source - entry->name, name) || !streq(entry->source, source)) {
            ok = 0;
            break;
        }
        entry->kind = kind;
    }
    s->host.heap_free(index.entries);
    ZipEntry **cursor_entry = &zip->entries;
    while (*cursor_entry) {
        ZipEntry *entry = *cursor_entry;
        if (entry->kind == PACK_EXPORT_SKIP) {
            *cursor_entry = entry->next;
            s->host.heap_free(entry);
        } else {
            cursor_entry = &entry->next;
        }
    }
    if (ok && add_blocks) {
        static const char name[] = "blocks.json";
        ZipEntry *entry = static_cast<ZipEntry *>(s->host.heap_alloc(sizeof(*entry) + sizeof(name) + 1));
        if (entry) {
            zero(entry, sizeof(*entry));
            cp(entry->name, name, sizeof(name));
            entry->name[sizeof(name)] = 0;
            entry->source = entry->name + sizeof(name);
            entry->kind = PACK_EXPORT_BLOCKS;
            entry->next = zip->entries;
            zip->entries = entry;
        } else {
            ok = 0;
        }
    }
    zip->entries = sort_entries(zip->entries);
    zip->count = 0;
    for (ZipEntry *entry = zip->entries; entry; entry = entry->next) {
        zip->count++;
    }
    return ok && zip->count <= ZIP_FILES;
}

static int collect(ZipWriter *zip, const char *root, int mcpe, int rotate_textures) {
    int ok = 1;
    u32 depth = 0;
    char path[WT_FS_MAX_PATH], name[WT_FS_MAX_PATH], child[WT_FS_MAX_PATH];
    if (!wt_fs_open_directory(root, &zip->directories[0].handle)) {
        return 0;
    }
    depth = 1;
    while (ok && depth) {
        ZipDirectory *directory = &zip->directories[depth - 1];
        if (directory->next == directory->count) {
            if (!wt_fs_read_directory(&directory->handle, directory->entries, ZIP_DIRECTORY_BATCH, &directory->count)) {
                ok = 0;
                break;
            }
            directory->next = 0;
            if (!directory->count) {
                wt_fs_close_directory(&directory->handle);
                depth--;
                continue;
            }
        }
        const WtFsDirectoryEntry *entry = &directory->entries[directory->next++];
        ok = wt_fs_entry_name_utf8(entry, name, sizeof(name)) && wt_fs_validate_relative(name) &&
             wt_fs_join(child, sizeof(child), directory->relative, name) && wt_fs_join(path, sizeof(path), root, child);
        if (!ok) {
            break;
        }
        if (wt_fs_entry_is_directory(entry)) {
            if (depth == ZIP_DEPTH) {
                ok = 0;
                break;
            }
            ZipDirectory *next = &zip->directories[depth];
            next->next = next->count = 0;
            wt_fs_copy_text(next->relative, sizeof(next->relative), child);
            if (!wt_fs_open_directory(path, &next->handle)) {
                ok = 0;
                break;
            }
            depth++;
            continue;
        }
        if (streq(child, ".numc3ds-native.bin")) {
            continue;
        }
        long long size = wt_fs_entry_size(entry);
        if (mcpe) {
            size = 0;
        }
        if (!mcpe && __builtin_memcmp(root, "sdmc:", 5) && !wt_fs_file_size(path, &size)) {
            ok = 0;
            break;
        }
        if (zip->count >= ZIP_FILES || size < 0 || size > 0x7FFFFFFF) {
            ok = 0;
            break;
        }
        u32 name_capacity = text_len(child) + 1 + (mcpe ? ZIP_EXPORT_NAME_PREFIX : 0);
        ZipEntry *item = static_cast<ZipEntry *>(
            s->host.heap_alloc(sizeof(*item) + name_capacity + (mcpe ? text_len(path) + 1 : 0)));
        if (!item) {
            ok = 0;
            break;
        }
        zero(item, sizeof(*item));
        item->size = size;
        item->kind = PACK_EXPORT_FILE;
        cp(item->name, child, text_len(child) + 1);
        if (mcpe) {
            char *input = item->name + name_capacity;
            cp(input, path, text_len(path) + 1);
            item->source = input;
        }
        item->next = zip->entries;
        zip->entries = item;
        zip->count++;
    }
    while (depth) {
        wt_fs_close_directory(&zip->directories[--depth].handle);
    }
    if (ok) {
        zip->entries = sort_entries(zip->entries);
        if (mcpe && !project_entries(zip, root, rotate_textures)) {
            return 0;
        }
        for (ZipEntry *entry = zip->entries; entry && entry->next; entry = entry->next) {
            if (!text_compare(entry->name, entry->next->name)) {
                return 0;
            }
        }
    }
    return ok;
}

static int collect_readers(ZipWriter *zip, const char *source) {
    NativeInput **tail = &zip->inputs;
    for (ZipEntry *entry = zip->entries; entry; entry = entry->next) {
        u32 length = entry->source ? text_len(entry->source) + 1 : text_len(source) + text_len(entry->name) + 2;
        NativeInput *input = static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*input) + length));
        if (!input) {
            return 0;
        }
        input->next = nullptr;
        input->bytes = entry->size;
        input->texture = 0;
        if (entry->source) {
            cp(input->path, entry->source, length);
        } else {
            wt_fs_join(input->path, length, source, entry->name);
        }
        *tail = input;
        tail = &input->next;
    }
    return 1;
}
static void close_entries(ZipWriter *zip) {
    while (zip->inputs) {
        NativeInput *next = zip->inputs->next;
        s->host.heap_free(zip->inputs);
        zip->inputs = next;
    }
    while (zip->entries) {
        ZipEntry *next = zip->entries->next;
        s->host.heap_free(zip->entries);
        zip->entries = next;
    }
}
static int write_entry_begin(void *context, const NativeInput *) {
    ZipWriter *zip = static_cast<ZipWriter *>(context);
    ZipEntry *entry = zip->current;
    u8 header[sizeof(ZipLocalHeader)];
    zero(header, sizeof(header));
    put32(header, ZIP_LOCAL_SIGNATURE);
    put16(header + offsetof(ZipLocalHeader, version), ZIP_VERSION_20);
    put16(header + offsetof(ZipLocalHeader, flags), ZIP_FLAG_DESCRIPTOR | ZIP_FLAG_UTF8);
    put16(header + offsetof(ZipLocalHeader, date), ZIP_DOS_DATE_1980_01_01);
    put16(header + offsetof(ZipLocalHeader, name_length), text_len(entry->name));
    entry->offset = zip->offset;
    zip->crc = ~0u;
    return write_bytes(zip, header, sizeof(header)) && write_bytes(zip, entry->name, text_len(entry->name));
}
static int write_entry_data(void *context, const NativeInput *, const void *bytes, u32 count) {
    ZipWriter *zip = static_cast<ZipWriter *>(context);
    return write_bytes(zip, bytes, count);
}
static int write_entry_checksums(void *context, const NativeInput *, const u8[32], u32 crc) {
    static_cast<ZipWriter *>(context)->crc = crc;
    return 1;
}
static int write_entry_end(void *context, const NativeInput *) {
    ZipWriter *zip = static_cast<ZipWriter *>(context);
    ZipEntry *entry = zip->current;
    u8 descriptor[sizeof(ZipDataDescriptor)];
    entry->crc = zip->crc;
    put32(descriptor, ZIP_DESCRIPTOR_SIGNATURE);
    put32(descriptor + offsetof(ZipDataDescriptor, crc), entry->crc);
    put32(descriptor + offsetof(ZipDataDescriptor, compressed_size), entry->size);
    put32(descriptor + offsetof(ZipDataDescriptor, size), entry->size);
    zip->current = entry->next;
    return write_bytes(zip, descriptor, sizeof(descriptor));
}

static int export_bytes(void *context, const void *bytes, u32 count) {
    ZipWriter *zip = static_cast<ZipWriter *>(context);
    zip->crc = pack_crc32_update(zip->crc, static_cast<const u8 *>(bytes), count);
    return write_bytes(zip, bytes, count);
}

static int write_exported(ZipWriter *zip, const char *source) {
    const PackExportStream stream = {export_bytes, zip};
    for (ZipEntry *entry = zip->entries; entry; entry = entry->next) {
        u32 size;
        if (!write_entry_begin(zip, nullptr) ||
            !pack_export_write(source, entry->source, entry->kind, &stream, &size)) {
            return 0;
        }
        entry->size = size;
        zip->crc = ~zip->crc;
        if (!write_entry_end(zip, nullptr)) {
            return 0;
        }
    }
    return 1;
}

static int write_directory(const char *source, const char *destination, u8 checksum[32], u32 *size,
                           int mcpe, int rotate_textures) {
    ZipWriter *zip = static_cast<ZipWriter *>(s->host.heap_alloc(sizeof(*zip)));
    if (!zip) {
        return 0;
    }
    zero(zip, sizeof(*zip));
    sha256_init(&zip->hash);
    int ok = collect(zip, source, mcpe, rotate_textures) && zip->count && (mcpe || collect_readers(zip, source));
    u64 archive_size = sizeof(ZipEndHeader);
    for (ZipEntry *entry = zip->entries; entry; entry = entry->next) {
        archive_size += entry->size + sizeof(ZipLocalHeader) + sizeof(ZipDataDescriptor) + sizeof(ZipCentralHeader) +
                        2u * text_len(entry->name);
    }
    ok = ok && archive_size <= 0x7FFFFFFF && wt_fs_delete_tree(destination) &&
         wt_fs_create_file(destination, mcpe ? 0 : archive_size) && wt_fs_open_file(destination, 1, &zip->output);
    zip->current = zip->entries;
    const PackInputVisitor visitor = {.begin = write_entry_begin,
                                      .data = write_entry_data,
                                      .end = write_entry_end,
                                      .checksum_flags = PACK_INPUT_CRC32,
                                      .checksums = write_entry_checksums,
                                      .resolve = {}};
    if (ok) {
        if (mcpe) {
            ok = write_exported(zip, source);
        } else {
            ok = pack_input_read(zip->inputs, &visitor, zip);
        }
    }
    u32 central = zip->offset;
    for (ZipEntry *entry = zip->entries; ok && entry; entry = entry->next) {
        u8 header[sizeof(ZipCentralHeader)];
        zero(header, sizeof(header));
        put32(header, ZIP_CENTRAL_SIGNATURE);
        put16(header + offsetof(ZipCentralHeader, creator_version), ZIP_VERSION_20);
        put16(header + offsetof(ZipCentralHeader, version), ZIP_VERSION_20);
        put16(header + offsetof(ZipCentralHeader, flags), ZIP_FLAG_DESCRIPTOR | ZIP_FLAG_UTF8);
        put16(header + offsetof(ZipCentralHeader, date), ZIP_DOS_DATE_1980_01_01);
        put32(header + offsetof(ZipCentralHeader, crc), entry->crc);
        put32(header + offsetof(ZipCentralHeader, compressed_size), entry->size);
        put32(header + offsetof(ZipCentralHeader, size), entry->size);
        put16(header + offsetof(ZipCentralHeader, name_length), text_len(entry->name));
        put32(header + offsetof(ZipCentralHeader, local_offset), entry->offset);
        ok = write_bytes(zip, header, sizeof(header)) && write_bytes(zip, entry->name, text_len(entry->name));
    }
    u8 end[sizeof(ZipEndHeader)];
    zero(end, sizeof(end));
    put32(end, ZIP_END_SIGNATURE);
    put16(end + offsetof(ZipEndHeader, disk_entries), zip->count);
    put16(end + offsetof(ZipEndHeader, entries), zip->count);
    put32(end + offsetof(ZipEndHeader, directory_size), zip->offset - central);
    put32(end + offsetof(ZipEndHeader, directory_offset), central);
    if (ok) {
        ok = write_bytes(zip, end, sizeof(end)) && flush_output(zip) && wt_fs_flush(&zip->output);
    }
    if (zip->output.handle) {
        wt_fs_close_file(&zip->output);
    }
    if (ok) {
        sha256_final(&zip->hash, checksum);
        *size = zip->offset;
    }
    close_entries(zip);
    s->host.heap_free(zip);
    if (!ok) {
        wt_fs_delete_tree(destination);
    }
    return ok;
}

int pack_archive_write_directory(const char *source, const char *destination, u8 checksum[32], u32 *size) {
    return write_directory(source, destination, checksum, size, 0, 1);
}

int pack_archive_write_mcpe(const char *source, const char *destination, u8 checksum[32], u32 *size,
                            int rotate_textures) {
    /* SD files grow during writes; extdata requires a fixed size before creation */
    if (!destination || text_len(destination) < 6 || __builtin_memcmp(destination, "sdmc:/", 6)) {
        return 0;
    }
    return write_directory(source, destination, checksum, size, 1, rotate_textures);
}

int pack_archive_directory_digest(const char *source, u8 digest[32]) {
    ZipWriter *zip = static_cast<ZipWriter *>(s->host.heap_alloc(sizeof(*zip)));
    if (!zip) {
        return 0;
    }
    zero(zip, sizeof(*zip));
    int ok = collect(zip, source, 0, 1) && zip->count && collect_readers(zip, source);
    u32 prefix = text_len(source);
    if (prefix && source[prefix - 1] != '/') {
        prefix++;
    }
    if (ok) {
        ok = pack_native_input_digest(zip->inputs, prefix, 3, digest);
    }
    close_entries(zip);
    s->host.heap_free(zip);
    return ok;
}
