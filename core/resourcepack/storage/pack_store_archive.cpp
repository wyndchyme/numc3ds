#include "pack_store_internal.h"
#include "../../state.h"

/* CTR-SDK IArchive/IFile slots are defined in fs_UserArchive.h */
enum { STORE_NOT_FOUND = 0xC8804464u, STORE_UNSUPPORTED = 0xE0C046F8u };
struct StoreFile {
    const u32 *vtable;
    PackStore *store;
    WtFsFile *data;
    u32 offset, bytes;
    int priority;
};
static int unavailable(void *) {
    return STORE_UNSUPPORTED;
}
static int file_read(StoreFile *file, int *read, long long offset, void *out, u32 count) {
    *read = 0;
    if (offset < 0 || static_cast<u64>(offset) > file->bytes || !out) {
        return STORE_UNSUPPORTED;
    }
    if (count > file->bytes - static_cast<u32>(offset)) {
        count = file->bytes - static_cast<u32>(offset);
    }
    if (!count) {
        return 0;
    }
    u32 bytes;
    if (!wt_fs_read(file->data, static_cast<u64>(file->offset) + offset, out, count, &bytes)) {
        return STORE_UNSUPPORTED;
    }
    *read = bytes;
    return 0;
}
static int file_size(StoreFile *file, long long *size) {
    *size = file->bytes;
    return 0;
}
static int file_priority(StoreFile *file, int priority) {
    file->priority = priority;
    return 0;
}
static int file_get_priority(StoreFile *file, int *priority) {
    *priority = file->priority;
    return 0;
}
static u32 file_handle(StoreFile *) {
    return 0;
}
static void file_detach(StoreFile *) {
}
static void file_destroy(StoreFile *) {
}
static void file_close(StoreFile *file) {
    pack_store_lock();
    file->store->references--;
    pack_store_unlock();
    s->host.heap_free(file);
}
static const u32 file_vtable[] = {
    reinterpret_cast<u32>(file_read),     reinterpret_cast<u32>(unavailable),       reinterpret_cast<u32>(unavailable),
    reinterpret_cast<u32>(file_size),     reinterpret_cast<u32>(unavailable),       reinterpret_cast<u32>(unavailable),
    reinterpret_cast<u32>(file_priority), reinterpret_cast<u32>(file_get_priority), reinterpret_cast<u32>(unavailable),
    reinterpret_cast<u32>(unavailable),   reinterpret_cast<u32>(file_handle),       reinterpret_cast<u32>(file_detach),
    reinterpret_cast<u32>(file_close),    reinterpret_cast<u32>(file_destroy),      reinterpret_cast<u32>(file_close)};
static int archive_open(void *, void **out, const WtFsLowPath *path, u32 mode) {
    *out = nullptr;
    if (mode != 1 || !path || path->type != 4 || !path->data || path->length < 2 || path->length > WT_FS_MAX_WIDE * 2) {
        return STORE_UNSUPPORTED;
    }
    WtFsDirectoryEntry wide;
    zero(&wide, sizeof(wide));
    cp(wide.entry_name, path->data, path->length);
    if (wide.entry_name[path->length / 2 - 1]) {
        return STORE_UNSUPPORTED;
    }
    char relative[WT_FS_MAX_PATH], virtual_path[WT_FS_MAX_PATH], logical[WT_FS_MAX_PATH], root[PACK_STORE_ROOT_BYTES];
    if (!wt_fs_entry_name_utf8(&wide, relative, sizeof(relative)) ||
        !wt_fs_join(virtual_path, sizeof(virtual_path), "numpack:", relative[0] == '/' ? relative + 1 : relative) ||
        !pack_store_logical(logical, sizeof(logical), virtual_path)) {
        return STORE_NOT_FOUND;
    }
    const char *name = pack_store_relative(logical, root);
    if (!name || !pack_store_valid_entry(name)) {
        return STORE_NOT_FOUND;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    PackStoreEntry *entry = store ? pack_store_find(store, name) : nullptr;
    StoreFile *file = static_cast<StoreFile *>(
        entry && (entry->flags == 0 || (entry->flags == PACK_STORE_GENERATED && !store->generated_active))
            ? s->host.heap_alloc(sizeof(*file))
            : nullptr);
    if (file) {
        file->vtable = file_vtable;
        file->store = store;
        file->data = entry->flags & PACK_STORE_GENERATED ? &store->generated_read : &store->data;
        file->offset = entry->offset;
        file->bytes = entry->bytes;
        file->priority = 0;
        store->references++;
        *out = file;
    }
    pack_store_unlock();
    return file ? 0 : static_cast<int>(STORE_NOT_FOUND);
}
static void archive_destroy(void *) {
}
static const u32 archive_vtable[] = {reinterpret_cast<u32>(archive_open),    reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(unavailable),     reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(unavailable),     reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(unavailable),     reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(unavailable),     reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(unavailable),     reinterpret_cast<u32>(unavailable),
                                     reinterpret_cast<u32>(archive_destroy), reinterpret_cast<u32>(archive_destroy),
                                     reinterpret_cast<u32>(archive_destroy)};
static const u32 *archive = archive_vtable;
constinit static int mounted{};
int pack_store_mount() {
    pack_store_lock();
    if (!mounted) {
        mounted = reinterpret_cast<int (*)(const char *, void *, int, int)>(SEAM_nn_fs_RegisterArchive)(
                      "numpack:", &archive, 0, 0) >= 0;
    }
    int ready = mounted;
    pack_store_unlock();
    return ready;
}
