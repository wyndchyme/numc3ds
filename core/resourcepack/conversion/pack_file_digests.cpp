#include "pack_file_digests.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../util/string_util.h"

struct FileDigest {
    u32 name, bytes;
    u8 digest[32];
};
struct PackFileDigests {
    u32 count;
    FileDigest files[];
};

PackFileDigests *pack_file_digests_create(const NativeInput *inputs, u32 prefix) {
    u32 count = 0;
    u32 names = 0;
    for (const NativeInput *p = inputs; p; p = p->next) {
        count++;
        names += text_len(p->path + prefix) + 1;
    }
    if (!count || count > 8192 || names > 8192 * WT_FS_MAX_PATH) {
        return nullptr;
    }
    u32 offset = sizeof(PackFileDigests) + count * sizeof(FileDigest);
    PackFileDigests *files = static_cast<PackFileDigests *>(s->host.heap_alloc(offset + names));
    if (!files) {
        return nullptr;
    }
    files->count = count;
    u32 i = 0;
    for (const NativeInput *p = inputs; p; p = p->next, i++) {
        u32 length = text_len(p->path + prefix) + 1;
        files->files[i].name = offset;
        files->files[i].bytes = p->bytes;
        cp(reinterpret_cast<u8 *>(files) + offset, p->path + prefix, length);
        offset += length;
    }
    return files;
}
void pack_file_digests_set(PackFileDigests *files, u32 index, const u8 digest[32]) {
    if (files && index < files->count) {
        cp(files->files[index].digest, digest, 32);
    }
}
int pack_file_digests_find(const PackFileDigests *files, const char *path, u8 digest[32], u32 *bytes) {
    if (!files) {
        return -1;
    }
    u32 low = 0;
    u32 high = files->count;
    while (low < high) {
        u32 middle = low + (high - low) / 2;
        int order = text_compare(path, reinterpret_cast<const char *>(files) + files->files[middle].name);
        if (!order) {
            if (digest) {
                cp(digest, files->files[middle].digest, 32);
            }
            if (bytes) {
                *bytes = files->files[middle].bytes;
            }
            return 1;
        }
        if (order < 0) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return 0;
}
void pack_file_digests_close(PackFileDigests *files) {
    if (files) {
        s->host.heap_free(files);
    }
}

const void *pack_file_digests_data(const PackFileDigests *files, u32 *size) {
    if (!files || !files->count) {
        return nullptr;
    }
    u32 offset = files->files[files->count - 1].name;
    *size = offset + text_len(reinterpret_cast<const char *>(files) + offset) + 1;
    return files;
}

int pack_file_digests_validate(const void *bytes, u32 size) {
    if (!bytes || size < sizeof(PackFileDigests)) {
        return 0;
    }
    const PackFileDigests *source = static_cast<const PackFileDigests *>(bytes);
    u32 count = source->count;
    if (!count || count > 8192 || size < sizeof(*source) + count * sizeof(FileDigest)) {
        return 0;
    }
    u32 offset = sizeof(*source) + count * sizeof(FileDigest);
    const char *previous = nullptr;
    for (u32 i = 0; i < count; i++) {
        if (source->files[i].name != offset || source->files[i].bytes > 0x7FFFFFFF) {
            return 0;
        }
        u32 length = 0;
        while (offset + length < size && length < WT_FS_MAX_PATH && static_cast<const char *>(bytes)[offset + length]) {
            length++;
        }
        if (!length || length == WT_FS_MAX_PATH || offset + length >= size) {
            return 0;
        }
        const char *name = static_cast<const char *>(bytes) + offset;
        if (!wt_fs_validate_relative(name) || (previous && text_compare(previous, name) >= 0)) {
            return 0;
        }
        previous = name;
        offset += length + 1;
    }
    if (offset != size) {
        return 0;
    }
    return 1;
}

struct DigestScan {
    PackFileDigests *files;
    Sha256Context sha;
    u32 index;
};
static int begin(void *context, const NativeInput *) {
    sha256_init(&static_cast<DigestScan *>(context)->sha);
    return 1;
}
static int data(void *context, const NativeInput *, const void *bytes, u32 size) {
    sha256_update(&static_cast<DigestScan *>(context)->sha, bytes, size);
    return 1;
}
static int end(void *context, const NativeInput *) {
    DigestScan *scan = static_cast<DigestScan *>(context);
    u8 digest[32];
    sha256_final(&scan->sha, digest);
    pack_file_digests_set(scan->files, scan->index++, digest);
    return 1;
}

static int collect(const char *path, NativeInput **inputs, u32 *count, u32 depth) {
    if (depth == 16) {
        return 0;
    }
    WtFsDirectory directory;
    WtFsDirectoryEntry *entries =
        static_cast<WtFsDirectoryEntry *>(s->host.heap_alloc(sizeof(*entries) * WT_FS_DIRECTORY_BATCH));
    if (!entries) {
        return 0;
    }
    if (!wt_fs_open_directory(path, &directory)) {
        s->host.heap_free(entries);
        return 0;
    }
    int result = 1;
    int n;
    while (result) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &n)) {
            result = 0;
            break;
        }
        if (!n) {
            break;
        }
        for (int i = 0; i < n && result; i++) {
            char name[WT_FS_MAX_PATH], child[WT_FS_MAX_PATH];
            if (!wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) || !wt_fs_validate_relative(name) ||
                !wt_fs_join(child, sizeof(child), path, name)) {
                result = 0;
                break;
            }
            if (wt_fs_entry_is_directory(&entries[i])) {
                result = collect(child, inputs, count, depth + 1);
                continue;
            }
            u64 size = wt_fs_entry_size(&entries[i]);
            if (++*count > 8192 || size > 0x7fffffff) {
                result = 0;
                break;
            }
            NativeInput *input = static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*input) + text_len(child) + 1));
            if (!input) {
                result = 0;
                break;
            }
            input->bytes = size;
            input->texture = 0;
            cp(input->path, child, text_len(child) + 1);
            NativeInput **at = inputs;
            while (*at && text_compare((*at)->path, child) < 0) {
                at = &(*at)->next;
            }
            input->next = *at;
            *at = input;
        }
    }
    wt_fs_close_directory(&directory);
    s->host.heap_free(entries);
    return result;
}

PackFileDigests *pack_file_digests_scan(const char *directory) {
    NativeInput *inputs = nullptr;
    u32 count = 0;
    u32 prefix = text_len(directory);
    if (prefix && directory[prefix - 1] != '/') {
        prefix++;
    }
    DigestScan scan = {};
    if (collect(directory, &inputs, &count, 0)) {
        scan.files = pack_file_digests_create(inputs, prefix);
    }
    const PackInputVisitor visitor = {
        .begin = begin, .data = data, .end = end, .checksum_flags = {}, .checksums = {}, .resolve = {}};
    if (scan.files && !pack_input_read(inputs, &visitor, &scan)) {
        pack_file_digests_close(scan.files);
        scan.files = nullptr;
    }
    while (inputs) {
        NativeInput *next = inputs->next;
        s->host.heap_free(inputs);
        inputs = next;
    }
    return scan.files;
}
