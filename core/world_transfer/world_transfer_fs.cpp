#include "../../diagnostics/progress_trace.h"

#include "world_transfer_fs.h"
#include "../resourcepack/storage/pack_store.h"
#include "../state.h"

enum {
    FILE_VTBL_CLOSE = 12,
    DIRECTORY_VTBL_CLOSE = 1,
    ARCHIVE_VTBL_EXISTS = 5,
};

enum {
    ARCHIVE_VTBL_FLUSH = 12,
    FILE_VTBL_FLUSH = 5,
    ARCHIVE_VTBL_CREATE_FILE = 6,
    ARCHIVE_VTBL_DELETE_FILE = 2,
    ARCHIVE_VTBL_CREATE_DIRECTORY = 7,
    ARCHIVE_VTBL_DELETE_DIRECTORY = 4,
    ARCHIVE_VTBL_RENAME_FILE = 3,
    ARCHIVE_VTBL_FREE_BYTES = 11,
};

enum { WT_FS_READ_MODE = 1u, WT_FS_WRITE_MODE = 2u, WT_FS_MAX_DELETE_DEPTH = 16u };

constinit static int wt_sdmc_state{};
static int wt_fs_delete_file_raw(const char *path);
static int wt_fs_mkdirs_raw(const char *path);

using WtOpenSpecialArchiveFn = int (*)(void **, u32);
using WtRegisterArchiveFn = int (*)(const char *, void *, int, int);
using WtFindArchiveWideFn = void *(*)(const wt_u16 *);
using WtFindArchiveCharFn = void *(*)(const char *);
using WtInitializeDirectoryFn = void (*)(void **, wt_u16 *);
using WtReadFileFn = int (*)(int *, void *, long long, void *, u32);
using WtWriteFileFn = int (*)(int *, void *, long long, const void *, u32, int);
using WtReadDirectoryFn = int (*)(int *, void *, WtFsDirectoryEntry *, int);
using WtCloseFn = void (*)(void *);
using WtArchiveOpenFileFn = int (*)(void *, void **, const WtFsLowPath *, u32);
using WtArchiveOpenDirectoryFn = int (*)(void *, void **, const WtFsLowPath *);
using WtArchivePathFn = int (*)(void *, const WtFsLowPath *);
using WtArchiveCreateFileFn = int (*)(void *, const WtFsLowPath *, long long);
using WtArchiveFreeBytesFn = int (*)(void *, long long *);

int wt_fs_copy_text(char *out, unsigned cap, const char *text) {
    unsigned i = 0;
    if (!out || !cap) {
        return 0;
    }
    if (!text) {
        text = "";
    }
    while (text[i] && i + 1 < cap) {
        out[i] = text[i];
        i++;
    }
    out[i] = 0;
    return !text[i];
}

int wt_fs_utf8_next(const char **at, u32 *out) {
    const u8 *p = reinterpret_cast<const u8 *>(*at);
    u32 cp, n, min;
    if (!p || !*p) {
        return 0;
    }
    if (p[0] < 0x80) {
        cp = p[0];
        n = 1;
        min = 0;
    } else if (p[0] >= 0xC2 && p[0] <= 0xDF) {
        cp = p[0] & 0x1F;
        n = 2;
        min = 0x80;
    } else if (p[0] >= 0xE0 && p[0] <= 0xEF) {
        cp = p[0] & 0x0F;
        n = 3;
        min = 0x800;
    } else if (p[0] >= 0xF0 && p[0] <= 0xF4) {
        cp = p[0] & 7;
        n = 4;
        min = 0x10000;
    } else {
        return 0;
    }
    for (unsigned i = 1; i < n; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            return 0;
        }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    if (cp < min || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        return 0;
    }
    *at = reinterpret_cast<const char *>(p + n);
    *out = cp;
    return 1;
}

static int wt_utf8_valid(const char *text) {
    const char *p = text;
    u32 cp;
    while (p && *p) {
        if (!wt_fs_utf8_next(&p, &cp)) {
            return 0;
        }
    }
    return 1;
}

static int wt_make_wide(const char *path, wt_u16 *out, unsigned cap, unsigned *units_out) {
    const char *p = path;
    u32 cp;
    unsigned n = 0;
    if (!path || !out || cap < 2 || !wt_utf8_valid(path)) {
        return 0;
    }
    while (*p) {
        if (!wt_fs_utf8_next(&p, &cp)) {
            return 0;
        }
        if (cp <= 0xFFFFu) {
            if (n + 1 >= cap) {
                return 0;
            }
            out[n++] = static_cast<wt_u16>(cp);
        } else {
            if (n + 2 >= cap) {
                return 0;
            }
            cp -= 0x10000u;
            out[n++] = static_cast<wt_u16>(0xD800u + (cp >> 10));
            out[n++] = static_cast<wt_u16>(0xDC00u + (cp & 0x3FFu));
        }
    }
    out[n] = 0;
    for (unsigned i = 0; i < n; i++) {
        if (out[i] == 0) {
            return 0;
        }
    }
    if (units_out) {
        *units_out = n;
    }
    return n > 0;
}

static int wt_prefix_colon(const wt_u16 *wide, unsigned units, unsigned *colon) {
    for (unsigned i = 0; i < units; i++) {
        if (wide[i] == ':') {
            if (colon) {
                *colon = i;
            }
            return 1;
        }
    }
    return 0;
}

static int wt_make_archive_path(const char *path, wt_u16 *wide, unsigned cap, void **archive, WtFsLowPath *low) {
    unsigned units, colon;
    if (!wt_make_wide(path, wide, cap, &units) || !wt_prefix_colon(wide, units, &colon) || colon == 0 ||
        colon + 1 >= units) {
        return 0;
    }
    void *a = reinterpret_cast<WtFindArchiveWideFn>(SEAM_nn_fs_FindArchiveWide)(wide);
    if (!a) {
        return 0;
    }
    unsigned int sub_units = units - colon - 1;
    low->type = 4;
    low->data = wide + colon + 1;
    low->length = (sub_units + 1u) * 2u;
    if (archive) {
        *archive = a;
    }
    return 1;
}

static int wt_result(int value) {
    return value >= 0;
}
static int wt_result_is_verification_failed(int value) {
    u32 result = static_cast<u32>(value);
    u32 module = (result >> 10) & 0xffu;
    u32 description = result & 0x3ffu;
    return value < 0 && module == 17u && description >= 390u && description <= 399u;
}

int wt_fs_mount_sdmc() {
    void *archive = nullptr;
    if (wt_sdmc_state == 1) {
        return 1;
    }
    if (reinterpret_cast<WtFindArchiveCharFn>(SEAM_nn_fs_FindArchiveChar)("sdmc:")) {
        wt_sdmc_state = 1;
        return 1;
    }
    int result = reinterpret_cast<WtOpenSpecialArchiveFn>(SEAM_nn_fs_OpenSpecialArchiveRaw)(&archive, 9u);
    if (!wt_result(result) || !archive) {
        wt_sdmc_state = -1;
        return 0;
    }
    result = reinterpret_cast<WtRegisterArchiveFn>(SEAM_nn_fs_RegisterArchive)("sdmc:", archive, 0, 0);
    if (!wt_result(result)) {
        void **vtable = *static_cast<void ***>(archive);
        if (vtable && vtable[ARCHIVE_VTBL_FLUSH]) {
            reinterpret_cast<void (*)(void *)>(vtable[ARCHIVE_VTBL_FLUSH])(archive);
        }
        wt_sdmc_state = -1;
        return 0;
    }
    wt_sdmc_state = 1;
    return 1;
}

int wt_fs_sdmc_ready() {
    return wt_sdmc_state == 1;
}

int wt_fs_open_file_result(const char *path, int write, WtFsFile *out, s32 *result_out) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    char physical[WT_FS_MAX_PATH];
    WtFsLowPath low;
    void *archive = nullptr;
    void *handle = nullptr;
    if (result_out) {
        *result_out = 0;
    }
    if (!out) {
        return 0;
    }
    out->handle = nullptr;
    if (!pack_store_path(physical, sizeof(physical), path) ||
        !wt_make_archive_path(physical, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return 0;
    }
    /* writers create the exact-size file through the archive first.  Opening that existing file with OPEN_MODE_CREATE
     * is rejected by extdata and SDMC */
    const int result = reinterpret_cast<WtArchiveOpenFileFn>((*static_cast<void ***>(archive))[0])(
        archive, &handle, &low, write ? WT_FS_WRITE_MODE : WT_FS_READ_MODE);
    if (result_out) {
        *result_out = result;
    }
    if (!wt_result(result) || !handle) {
        if (result_out) {
            progress_trace("fs", "open-failed", path, static_cast<u32>(write != 0), 0, result);
        }
        return 0;
    }
    out->handle = handle;
    return 1;
}

int wt_fs_open_file(const char *path, int write, WtFsFile *out) {
    return wt_fs_open_file_result(path, write, out, nullptr);
}
void wt_fs_close_file(WtFsFile *file) {
    if (file && file->handle) {
        reinterpret_cast<WtCloseFn>((*static_cast<void ***>(file->handle))[FILE_VTBL_CLOSE])(file->handle);
        file->handle = nullptr;
    }
}
int wt_fs_read(WtFsFile *file, long long offset, void *buffer, u32 size, u32 *out_bytes) {
    int count = 0;
    if (out_bytes) {
        *out_bytes = 0;
    }
    if (!file || !file->handle || !buffer) {
        return 0;
    }
    int result = reinterpret_cast<WtReadFileFn>(SEAM_nn_fs_TryReadFile)(&count, file->handle, offset, buffer, size);
    if (!wt_result(result) || count < 0) {
        progress_trace("fs", "read-failed", "", offset, size, result);
        return 0;
    }
    if (out_bytes) {
        *out_bytes = static_cast<u32>(count);
    }
    return 1;
}
int wt_fs_read_unwritten_as_zero(WtFsFile *file, long long offset, void *buffer, u32 size, u32 *out_bytes) {
    int count = 0;
    if (out_bytes) {
        *out_bytes = 0;
    }
    if (!file || !file->handle || !buffer) {
        return 0;
    }
    int result = reinterpret_cast<WtReadFileFn>(SEAM_nn_fs_TryReadFile)(&count, file->handle, offset, buffer, size);
    if (wt_result(result) && count >= 0) {
        if (out_bytes) {
            *out_bytes = static_cast<u32>(count);
        }
        return 1;
    } /* CTR-SDK says unwritten parts of fixed size extdata files can return ResultVerificationFailed, so export writes
       those sparse pages as zeroes. only use on files where unwritten = empty */
    if (wt_result_is_verification_failed(result)) {
        zero(buffer, size);
        if (out_bytes) {
            *out_bytes = size;
        }
        progress_trace("fs", "unwritten-page-zeroed", "", offset, size, result);
        return 1;
    }
    progress_trace("fs", "read-failed", "", offset, size, result);
    return 0;
}
static int wt_fs_write_mode(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes, int flush,
                            s32 *result_out = nullptr) {
    int count = 0;
    if (result_out) {
        *result_out = 0;
    }
    if (out_bytes) {
        *out_bytes = 0;
    }
    if (!file || !file->handle || (!buffer && size)) {
        return 0;
    }
    if (!size) {
        return !flush || wt_fs_flush(file);
    }
    int result =
        reinterpret_cast<WtWriteFileFn>(SEAM_nn_fs_TryWriteFile)(&count, file->handle, offset, buffer, size, flush);
    if (result_out) {
        *result_out = result;
    }
    if (!wt_result(result) || count < 0) {
        progress_trace("fs", "write-failed", "", offset, size, result);
        return 0;
    }
    if (out_bytes) {
        *out_bytes = static_cast<u32>(count);
    }
    return 1;
}

int wt_fs_write(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes) {
    return wt_fs_write_mode(file, offset, buffer, size, out_bytes, 1);
}

int wt_fs_write_result(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes, s32 *result) {
    return wt_fs_write_mode(file, offset, buffer, size, out_bytes, 1, result);
}

int wt_fs_write_unflushed(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes) {
    return wt_fs_write_mode(file, offset, buffer, size, out_bytes, 0);
}

int wt_fs_flush(WtFsFile *file) {
    void **vtable;
    if (!file || !file->handle || !(vtable = *static_cast<void ***>(file->handle)) || !vtable[FILE_VTBL_FLUSH]) {
        return 0;
    }
    /* CTR-SDK UserFileSystem::TryFlush dispatches IFile's slot at +0x14 */
    int result = reinterpret_cast<int (*)(void *)>(vtable[FILE_VTBL_FLUSH])(file->handle);
    if (!wt_result(result)) {
        progress_trace("fs", "flush-failed", "", 0, 0, result);
        return 0;
    }
    return 1;
}

int wt_fs_create_file(const char *path, long long size) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    if (pack_store_applies(path) && wt_fs_file_exists(path)) {
        return 0;
    }
    void *archive;
    if (!wt_make_archive_path(path, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(archive);
    if (!vtable || !vtable[ARCHIVE_VTBL_CREATE_FILE]) {
        return 0;
    }
    {
        int result = reinterpret_cast<WtArchiveCreateFileFn>(vtable[ARCHIVE_VTBL_CREATE_FILE])(archive, &low, size);
        if (!wt_result(result) && pack_store_entry_path(path)) {
            char parent[WT_FS_MAX_PATH];
            WtFsDirectory directory;
            if (!wt_fs_copy_text(parent, sizeof(parent), path)) {
                return 0;
            }
            for (u32 i = text_len(parent); i; i--) {
                if (parent[i - 1] == '/') {
                    parent[i - 1] = 0;
                    break;
                }
            }
            if (!wt_fs_open_directory(parent, &directory)) {
                return 0;
            }
            wt_fs_close_directory(&directory);
            if (wt_fs_mkdirs_raw(parent)) {
                result = reinterpret_cast<WtArchiveCreateFileFn>(vtable[ARCHIVE_VTBL_CREATE_FILE])(archive, &low, size);
            }
        }
        if (!wt_result(result)) {
            return 0;
        }
        if (!pack_store_record_file(path, size)) {
            (void)wt_fs_delete_file_raw(path);
            return 0;
        }
        return 1;
    }
}
static int wt_fs_delete_file_raw(const char *path) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    void *archive;
    if (!wt_make_archive_path(path, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(archive);
    if (!vtable || !vtable[ARCHIVE_VTBL_DELETE_FILE]) {
        return 0;
    }
    {
        int result = reinterpret_cast<WtArchivePathFn>(vtable[ARCHIVE_VTBL_DELETE_FILE])(archive, &low);
        return wt_result(result);
    }
}
int wt_fs_delete_file(const char *path) {
    int stored = pack_store_delete(path);
    return stored < 0 || stored == 2 ? wt_fs_delete_file_raw(path) : stored;
}
int wt_fs_get_file_size(const WtFsFile *file, long long *out_size) {
    if (out_size) {
        *out_size = 0;
    }
    if (!file || !file->handle || !out_size) {
        return 0;
    }
    void *handle;
    handle = reinterpret_cast<void *>(reinterpret_cast<u32>(file->handle) & ~1u);
    return wt_result(reinterpret_cast<int (*)(long long *, void *)>(SEAM_nn_fs_TryGetSize)(out_size, handle));
}

int wt_fs_file_size(const char *path, long long *out_size) {
    WtFsFile file;
    if (out_size) {
        *out_size = 0;
    }
    if (!out_size || !wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    int result = wt_fs_get_file_size(&file, out_size);
    wt_fs_close_file(&file);
    return result;
}

int wt_fs_open_directory_raw(const char *path, WtFsDirectory *out) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    void *handle = nullptr;
    if (!out) {
        return 0;
    }
    out->handle = nullptr;
    out->layout = nullptr;
    if (!wt_make_wide(path, wide, WT_FS_MAX_WIDE, nullptr)) {
        return 0;
    }
    reinterpret_cast<WtInitializeDirectoryFn>(SEAM_nn_fs_FileManagerTryInitializeDirectory)(&handle, wide);
    if (!handle) {
        return 0;
    }
    out->handle = handle;
    return 1;
}
int wt_fs_open_directory(const char *path, WtFsDirectory *out) {
    if (!out) {
        return 0;
    }
    out->handle = out->layout = nullptr;
    int stored = pack_store_directory(path, out);
    return stored >= 0 ? stored : wt_fs_open_directory_raw(path, out);
}
void wt_fs_close_directory(WtFsDirectory *directory) {
    if (directory && directory->handle) {
        if (directory->layout) {
            pack_store_close_directory(directory->layout);
        } else {
            reinterpret_cast<WtCloseFn>((*static_cast<void ***>(directory->handle))[DIRECTORY_VTBL_CLOSE])(
                directory->handle);
        }
        directory->layout = nullptr;
        directory->handle = nullptr;
    }
}
int wt_fs_read_directory_raw(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int max_entries, int *out_count) {
    int count = 0;
    if (out_count) {
        *out_count = 0;
    }
    if (!directory || !directory->handle || !entries || max_entries <= 0) {
        return 0;
    }
    int result = reinterpret_cast<WtReadDirectoryFn>(SEAM_nn_fs_TryReadDirectory)(&count, directory->handle, entries,
                                                                                  max_entries);
    if (!wt_result(result) || count < 0) {
        return 0;
    }
    if (out_count) {
        *out_count = count;
    }
    return 1;
}
int wt_fs_read_directory(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int max_entries, int *out_count) {
    if (directory && directory->layout && entries && max_entries > 0) {
        int count;
        int result = pack_store_read_directory(directory, entries, max_entries, &count);
        if (out_count) {
            *out_count = count;
        }
        return result;
    }
    return wt_fs_read_directory_raw(directory, entries, max_entries, out_count);
}

int wt_fs_create_directory(const char *path) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    int stored = pack_store_create_directory(path);
    if (stored >= 0) {
        return stored;
    }
    void *archive;
    if (!wt_make_archive_path(path, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(archive);
    if (!vtable || !vtable[ARCHIVE_VTBL_CREATE_DIRECTORY]) {
        return 0;
    }
    {
        int result = reinterpret_cast<WtArchivePathFn>(vtable[ARCHIVE_VTBL_CREATE_DIRECTORY])(archive, &low);
        return wt_result(result);
    }
}
static int wt_fs_delete_directory_raw(const char *path) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    void *archive;
    if (!wt_make_archive_path(path, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(archive);
    if (!vtable || !vtable[ARCHIVE_VTBL_DELETE_DIRECTORY]) {
        return 0;
    }
    {
        int result = reinterpret_cast<WtArchivePathFn>(vtable[ARCHIVE_VTBL_DELETE_DIRECTORY])(archive, &low);
        return wt_result(result);
    }
}

int wt_fs_delete_directory(const char *path) {
    int stored = pack_store_remove_directory(path);
    if (stored == 0 || stored == 1) {
        return stored;
    }
    return wt_fs_delete_directory_raw(path);
}

static int wt_fs_mkdirs_raw(const char *path) {
    char part[WT_FS_MAX_PATH];
    if (!wt_fs_copy_text(part, sizeof(part), path)) {
        return 0;
    }
    u32 start = 0;
    while (part[start] && part[start] != ':') {
        start++;
    }
    if (!part[start]) {
        return 0;
    }
    for (u32 i = start + 1;; i++) {
        if (part[i] && part[i] != '/') {
            continue;
        }
        char saved = part[i];
        part[i] = 0;
        if (i > start + 1) {
            wt_u16 wide[WT_FS_MAX_WIDE];
            WtFsLowPath low;
            void *archive;
            WtFsDirectory directory;
            if (!wt_make_archive_path(part, wide, WT_FS_MAX_WIDE, &archive, &low)) {
                return 0;
            }
            void **vtable = *static_cast<void ***>(archive);
            int result = reinterpret_cast<WtArchivePathFn>(vtable[ARCHIVE_VTBL_CREATE_DIRECTORY])(archive, &low);
            if (!wt_result(result)) {
                if (!wt_fs_open_directory_raw(part, &directory)) {
                    return 0;
                }
                wt_fs_close_directory(&directory);
            }
        }
        part[i] = saved;
        if (!saved) {
            return 1;
        }
    }
}

static int wt_fs_delete_tree_inner(const char *path, unsigned depth) {
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    if (depth >= WT_FS_MAX_DELETE_DEPTH || !wt_fs_open_directory_raw(path, &directory)) {
        return 0;
    }
    for (;;) {
        if (!wt_fs_read_directory_raw(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            wt_fs_close_directory(&directory);
            return 0;
        }
        if (count == 0) {
            break;
        }
        for (int i = 0; i < count; i++) {
            char name[WT_FS_MAX_PATH], child[WT_FS_MAX_PATH];
            if (!wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) || !wt_fs_validate_relative(name) ||
                !wt_fs_join(child, sizeof(child), path, name)) {
                wt_fs_close_directory(&directory);
                return 0;
            }
            if (wt_fs_entry_is_directory(&entries[i])) {
                if (!wt_fs_delete_tree_inner(child, depth + 1u)) {
                    wt_fs_close_directory(&directory);
                    return 0;
                }
            } else if (!wt_fs_delete_file_raw(child)) {
                wt_fs_close_directory(&directory);
                return 0;
            }
        }
    }
    wt_fs_close_directory(&directory);
    return wt_fs_delete_directory_raw(path);
}

int wt_fs_delete_tree(const char *path) {
    int is_directory = 0;
    if (!path || !*path) {
        return 0;
    }
    if (!wt_fs_exists(path, &is_directory)) {
        return 1;
    }
    if (!is_directory) {
        return wt_fs_delete_file(path);
    }
    int stored = pack_store_remove_tree(path);
    if (!stored || !pack_store_forget(path)) {
        return 0;
    }
    if (stored == 2) {
        return 1;
    }
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    void *archive;
    if (wt_make_archive_path(path, wide, WT_FS_MAX_WIDE, &archive, &low) &&
        archive == reinterpret_cast<WtFindArchiveCharFn>(SEAM_nn_fs_FindArchiveChar)("sdmc:") &&
        *static_cast<void ***>(archive) && (*static_cast<void ***>(archive))[ARCHIVE_VTBL_EXISTS]) {
        return wt_result(
            reinterpret_cast<WtArchivePathFn>((*static_cast<void ***>(archive))[ARCHIVE_VTBL_EXISTS])(archive, &low));
    }
    return wt_fs_delete_tree_inner(path, 0);
}

int wt_fs_file_exists(const char *path) {
    WtFsFile file;
    if (!wt_fs_open_file(path, 0, &file)) {
        return 0;
    }
    wt_fs_close_file(&file);
    return 1;
}

int wt_fs_exists(const char *path, int *is_directory) {
    WtFsDirectory dir;
    if (is_directory) {
        *is_directory = 0;
    }
    if (wt_fs_file_exists(path)) {
        return 1;
    }
    if (wt_fs_open_directory(path, &dir)) {
        wt_fs_close_directory(&dir);
        if (is_directory) {
            *is_directory = 1;
        }
        return 1;
    }
    return 0;
}

static int wt_fs_move_tree(const char *source, const char *target, unsigned depth) {
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    if (depth >= WT_FS_MAX_DELETE_DEPTH || !wt_fs_create_directory(target) ||
        !wt_fs_open_directory(source, &directory)) {
        return 0;
    }
    for (;;) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            wt_fs_close_directory(&directory);
            return 0;
        }
        if (!count) {
            break;
        }
        for (int i = 0; i < count; i++) {
            char name[WT_FS_MAX_PATH], from[WT_FS_MAX_PATH], to[WT_FS_MAX_PATH];
            if (!wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) || !wt_fs_validate_relative(name) ||
                !wt_fs_join(from, sizeof(from), source, name) || !wt_fs_join(to, sizeof(to), target, name)) {
                wt_fs_close_directory(&directory);
                return 0;
            }
            int ok =
                wt_fs_entry_is_directory(&entries[i]) ? wt_fs_move_tree(from, to, depth + 1u) : wt_fs_rename(from, to);
            if (!ok) {
                wt_fs_close_directory(&directory);
                return 0;
            }
        }
    }
    wt_fs_close_directory(&directory);
    return wt_fs_delete_directory(source);
}

int wt_fs_rename(const char *current_path, const char *new_path) {
    wt_u16 current[WT_FS_MAX_WIDE], target[WT_FS_MAX_WIDE];
    WtFsLowPath a, b;
    progress_trace("fs", "rename-source", current_path, 0, 0, 0);
    progress_trace("fs", "rename-target", new_path, 0, 0, 0);
    void *archive_a;
    void *archive_b;
    if (!wt_make_archive_path(current_path, current, WT_FS_MAX_WIDE, &archive_a, &a) ||
        !wt_make_archive_path(new_path, target, WT_FS_MAX_WIDE, &archive_b, &b) || archive_a != archive_b) {
        return 0;
    }
    int is_directory;
    if (!wt_fs_exists(current_path, &is_directory)) {
        return 0;
    }
    if (is_directory) {
        return wt_fs_move_tree(current_path, new_path, 0);
    }
    int stored = pack_store_rename(current_path, new_path);
    if (stored >= 0) {
        return stored;
    }
    if (pack_store_applies(new_path) && wt_fs_exists(new_path, nullptr)) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(archive_a);
    if (!vtable || !vtable[ARCHIVE_VTBL_RENAME_FILE]) {
        return 0;
    }
    int result = reinterpret_cast<int (*)(void *, const WtFsLowPath *, const WtFsLowPath *)>(
        vtable[ARCHIVE_VTBL_RENAME_FILE])(archive_a, &a, &b);
    if (!wt_result(result)) {
        progress_trace("fs", "rename-failed", new_path, 0, 0, result);
    }
    return wt_result(result) && pack_store_record_rename(current_path, new_path);
}
int wt_fs_get_free_bytes(const char *archive_path, long long *out_bytes) {
    wt_u16 wide[WT_FS_MAX_WIDE];
    WtFsLowPath low;
    if (!out_bytes) {
        return WT_FS_CAPACITY_ERROR;
    }
    *out_bytes = 0;
    void *archive;
    if (!wt_make_archive_path(archive_path, wide, WT_FS_MAX_WIDE, &archive, &low)) {
        return WT_FS_CAPACITY_ERROR;
    }
    /* CTR-SDK GetArchiveFreeBytes is a save-data query, identify the mounted SD archive itself so aliases also
       report it as unsupported */
    if (archive == reinterpret_cast<WtFindArchiveCharFn>(SEAM_nn_fs_FindArchiveChar)("sdmc:")) {
        return WT_FS_CAPACITY_UNKNOWN;
    }
    void **vtable = *static_cast<void ***>(archive);
    if (!vtable || !vtable[ARCHIVE_VTBL_FREE_BYTES]) {
        return WT_FS_CAPACITY_ERROR;
    }
    {
        int result = reinterpret_cast<WtArchiveFreeBytesFn>(vtable[ARCHIVE_VTBL_FREE_BYTES])(archive, out_bytes);
        u32 module = (static_cast<u32>(result) >> 10) & 255u;
        u32 description = static_cast<u32>(result) & 1023u;
        if (result < 0 && module == 17u && description >= 760u && description <= 779u) {
            return WT_FS_CAPACITY_UNKNOWN;
        }
        return wt_result(result) && *out_bytes >= 0 ? WT_FS_CAPACITY_AVAILABLE : WT_FS_CAPACITY_ERROR;
    }
}

int wt_fs_mkdirs(const char *path) {
    char part[WT_FS_MAX_PATH];
    unsigned n = text_len(path);
    unsigned start = 0;
    if (!path || n == 0 || n >= sizeof(part) || !wt_fs_copy_text(part, sizeof(part), path)) {
        return 0;
    }
    int created;
    if (wt_fs_exists(path, &created)) {
        return created;
    }
    /* create our directories starting with the component after the archive colon, such as sdmc: */
    for (unsigned i = 0; i < n; i++) {
        if (part[i] == ':') {
            start = i + 1;
            break;
        }
    }
    for (unsigned i = start; i <= n; i++) {
        if (i == n || part[i] == '/') {
            if (i == start || (i == n && i > start && part[i - 1] == '/')) {
                continue;
            }
            {
                char saved = part[i];
                part[i] = 0;
                int exists = wt_fs_exists(part, &created);
                if (!exists) {
                    if (!wt_fs_create_directory(part)) {
                        part[i] = saved;
                        return 0;
                    }
                } else if (!created) {
                    part[i] = saved;
                    return 0;
                }
                part[i] = saved;
            }
        }
    }
    return 1;
}

int wt_fs_entry_initialize(WtFsDirectoryEntry *entry, const char *name, long long bytes, int directory) {
    if (!entry) {
        return 0;
    }
    zero(entry, sizeof(*entry));
    if (!wt_make_wide(name, entry->entry_name, WT_FS_MAX_ENTRY_NAME, nullptr)) {
        return 0;
    }
    entry->attributes[0] = directory != 0;
    entry->entry_size = bytes;
    return 1;
}

int wt_fs_entry_is_directory(const WtFsDirectoryEntry *entry) {
    return entry && entry->attributes[0] != 0;
}
long long wt_fs_entry_size(const WtFsDirectoryEntry *entry) {
    return entry ? entry->entry_size : 0;
}
int wt_fs_entry_name_utf8(const WtFsDirectoryEntry *entry, char *out, unsigned cap) {
    unsigned i = 0;
    unsigned n = 0;
    if (!entry || !out || cap < 2) {
        return 0;
    }
    while (i < WT_FS_MAX_ENTRY_NAME && entry->entry_name[i]) {
        u32 cp = entry->entry_name[i++];
        if (cp >= 0xD800u && cp <= 0xDBFFu) {
            wt_u16 high = static_cast<wt_u16>(cp);
            if (i >= WT_FS_MAX_ENTRY_NAME || entry->entry_name[i] < 0xDC00u || entry->entry_name[i] > 0xDFFFu) {
                return 0;
            }
            cp = 0x10000u + ((static_cast<u32>(high) - 0xD800u) << 10) + (entry->entry_name[i++] - 0xDC00u);
        } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
            return 0;
        }
        if (cp < 0x80u) {
            if (n + 1 >= cap) {
                return 0;
            }
            out[n++] = static_cast<char>(cp);
        } else if (cp < 0x800u) {
            if (n + 2 >= cap) {
                return 0;
            }
            out[n++] = static_cast<char>(0xC0u | (cp >> 6));
            out[n++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        } else if (cp < 0x10000u) {
            if (n + 3 >= cap) {
                return 0;
            }
            out[n++] = static_cast<char>(0xE0u | (cp >> 12));
            out[n++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[n++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        } else {
            if (n + 4 >= cap) {
                return 0;
            }
            out[n++] = static_cast<char>(0xF0u | (cp >> 18));
            out[n++] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
            out[n++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out[n++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    }
    out[n] = 0;
    return n > 0;
}

static int wt_component_equal(const char *start, unsigned length, const char *value) {
    if (text_len(value) != length) {
        return 0;
    }
    for (unsigned i = 0; i < length; i++) {
        if (start[i] != value[i]) {
            return 0;
        }
    }
    return 1;
}
int wt_fs_validate_relative(const char *path) {
    const char *p = path;
    if (!path || !*path || path[0] == '/' || path[0] == '\\') {
        return 0;
    }
    if (!wt_utf8_valid(path)) {
        return 0;
    }
    const char *component = path;
    unsigned int length = 0;
    while (*p) {
        if (*p == ':' || *p == '\\' || static_cast<u8>(*p) < 0x20u) {
            return 0;
        }
        if (*p == '/') {
            {
                if (length == 0 || wt_component_equal(component, length, ".") ||
                    wt_component_equal(component, length, "..")) {
                    return 0;
                }
                component = p + 1;
                length = 0;
            }
        } else {
            length++;
        }
        p++;
    }
    if (length == 0 || wt_component_equal(component, length, ".") || wt_component_equal(component, length, "..")) {
        return 0;
    }
    return 1;
}
int wt_fs_join(char *out, unsigned cap, const char *parent, const char *child) {
    if (!out || !cap || !parent || !child) {
        return 0;
    }
    unsigned int a = text_len(parent);
    unsigned int b = text_len(child);
    int slash = (a > 0 && parent[a - 1] != '/');
    if (a + b + (slash ? 1 : 0) + 1 > cap) {
        return 0;
    }
    cp(out, parent, a);
    if (slash) {
        out[a++] = '/';
    }
    cp(out + a, child, b);
    out[a + b] = 0;
    return 1;
}

constinit static int s_public_roots_ready{};
constinit static int s_private_roots_ready{};

int wt_fs_ensure_public_roots() {
    if (s_public_roots_ready && wt_fs_sdmc_ready()) {
        return 1;
    }
    if (!wt_fs_mount_sdmc()) {
        return 0;
    }
    if (!wt_fs_mkdirs("sdmc:/Minecraft 3DS/ImportedWorlds")) {
        return 0;
    }
    if (!wt_fs_mkdirs("sdmc:/Minecraft 3DS/ExportedWorlds")) {
        return 0;
    }
    if (!wt_fs_mkdirs("sdmc:/Minecraft 3DS/.numc3ds-transfer")) {
        return 0;
    }
    s_public_roots_ready = 1;
    return 1;
}
int wt_fs_ensure_private_roots() {
    if (s_private_roots_ready) {
        return 1;
    }
    if (!wt_fs_mkdirs("extdata:/numc3ds-transfer")) {
        return 0;
    }
    s_private_roots_ready = 1;
    return 1;
}

int wt_fs_directory_exists(const char *path) {
    int is_dir = 0;
    return wt_fs_exists(path, &is_dir) && is_dir;
}

int wt_fs_read_text(const char *path, u32 max_bytes, char **bytes_out, u32 *length_out) {
    WtFsFile file;
    long long file_size = 0;
    u32 read_bytes = 0;
    if (!path || !bytes_out || !length_out || !s || !s->host.heap_alloc) {
        return 0;
    }
    *bytes_out = nullptr;
    *length_out = 0;
    if (!wt_fs_file_size(path, &file_size) || file_size <= 0 || file_size > max_bytes) {
        return 0;
    }
    char *buf = static_cast<char *>(s->host.heap_alloc(static_cast<u32>(file_size) + 1));
    if (!buf) {
        return 0;
    }
    if (!wt_fs_open_file(path, 0, &file)) {
        s->host.heap_free(buf);
        return 0;
    }
    if (!wt_fs_read(&file, 0, buf, static_cast<u32>(file_size), &read_bytes) || read_bytes == 0) {
        wt_fs_close_file(&file);
        s->host.heap_free(buf);
        return 0;
    }
    wt_fs_close_file(&file);
    buf[read_bytes] = '\0';
    *bytes_out = buf;
    *length_out = read_bytes;
    return 1;
}
