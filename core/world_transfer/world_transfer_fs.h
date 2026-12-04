#ifndef NUMC3DS_WORLD_TRANSFER_FS_H
#define NUMC3DS_WORLD_TRANSFER_FS_H

#include "../rt.h"

/* bound paths to the CTR-SDK MAX_FILE_PATH_LENGTH before calling nn::fs */
enum { WT_FS_MAX_PATH = 512, WT_FS_MAX_WIDE = 262, WT_FS_MAX_ENTRY_NAME = 262, WT_FS_DIRECTORY_BATCH = 4 };

using wt_u16 = unsigned short;

struct WtFsLowPath {
    u32 type;
    const wt_u16 *data;
    u32 length;
};

/* this is the CTR-SDK DirectoryEntry layout for ARM/LE: 262 UTF-16 code
 * units, 16 bytes of short-name/attribute data, then an s64 size */
struct WtFsDirectoryEntry {
    wt_u16 entry_name[WT_FS_MAX_ENTRY_NAME];
    u8 short_name[16];
    u8 attributes[4];
    long long entry_size;
};

struct WtFsFile {
    void *handle;
};
struct WtFsDirectory {
    void *handle;
    void *layout;
};

int wt_fs_mount_sdmc();
int wt_fs_sdmc_ready();
int wt_fs_ensure_public_roots();
int wt_fs_ensure_private_roots();

int wt_fs_open_file(const char *path, int write, WtFsFile *out);
int wt_fs_open_file_result(const char *path, int write, WtFsFile *out, s32 *result);
void wt_fs_close_file(WtFsFile *file);
int wt_fs_read(WtFsFile *file, long long offset, void *buffer, u32 size, u32 *out_bytes);
int wt_fs_read_unwritten_as_zero(WtFsFile *file, long long offset, void *buffer, u32 size, u32 *out_bytes);
int wt_fs_write(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes);
int wt_fs_write_result(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes, s32 *result);
/* flush a completed sequence before closing or publishing the file */
int wt_fs_write_unflushed(WtFsFile *file, long long offset, const void *buffer, u32 size, u32 *out_bytes);
int wt_fs_flush(WtFsFile *file);
int wt_fs_create_file(const char *path, long long size);
int wt_fs_delete_file(const char *path);
int wt_fs_file_size(const char *path, long long *out_size);
int wt_fs_get_file_size(const WtFsFile *file, long long *out_size);

int wt_fs_open_directory(const char *path, WtFsDirectory *out);
int wt_fs_open_directory_raw(const char *path, WtFsDirectory *out);
int wt_fs_read_directory_raw(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int max_entries, int *out_count);
void wt_fs_close_directory(WtFsDirectory *directory);
int wt_fs_read_directory(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int max_entries, int *out_count);
int wt_fs_create_directory(const char *path);
int wt_fs_delete_directory(const char *path);
int wt_fs_delete_tree(const char *path);
int wt_fs_exists(const char *path, int *is_directory);
int wt_fs_file_exists(const char *path);
int wt_fs_directory_exists(const char *path);
/* reads a file of at most max_bytes into a NUL-terminated host-heap buffer, the caller frees *bytes_out with
   s->host.heap_free */
int wt_fs_read_text(const char *path, u32 max_bytes, char **bytes_out, u32 *length_out);
int wt_fs_rename(const char *current_path, const char *new_path);
enum { WT_FS_CAPACITY_ERROR = -1, WT_FS_CAPACITY_UNKNOWN = 0, WT_FS_CAPACITY_AVAILABLE = 1 };
/* Unsupported capacity queries leave create/write results authoritative */
int wt_fs_get_free_bytes(const char *archive_path, long long *out_bytes);
int wt_fs_mkdirs(const char *path);

int wt_fs_entry_initialize(WtFsDirectoryEntry *entry, const char *name, long long bytes, int directory);
int wt_fs_entry_is_directory(const WtFsDirectoryEntry *entry);
int wt_fs_entry_name_utf8(const WtFsDirectoryEntry *entry, char *out, unsigned cap);
long long wt_fs_entry_size(const WtFsDirectoryEntry *entry);

/* path and UTF-8 validation is shared by the manifest and service layers */
int wt_fs_validate_relative(const char *path);
int wt_fs_join(char *out, unsigned cap, const char *parent, const char *child);
int wt_fs_copy_text(char *out, unsigned cap, const char *text);
/* Decodes one UTF-8 scalar value and advances *at, Rejects overlong forms, surrogates, and values above U+10FFFF */
int wt_fs_utf8_next(const char **at, u32 *out);

#endif
