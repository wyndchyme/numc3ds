#include "pack_store_internal.h"

int pack_store_create_directory(const char *path) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative || !pack_store_valid_entry(relative)) {
        return -1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store) {
        pack_store_unlock();
        return -1;
    }
    char parent[WT_FS_MAX_PATH];
    wt_fs_copy_text(parent, sizeof(parent), relative);
    for (u32 i = text_len(parent); i; i--) {
        if (parent[i - 1] == '/') {
            parent[i - 1] = 0;
            PackStoreEntry *directory = pack_store_find(store, parent);
            if (!directory || (directory->flags & PACK_STORE_DELETED) || !(directory->flags & PACK_STORE_DIRECTORY)) {
                pack_store_unlock();
                return 0;
            }
            break;
        }
    }
    PackStoreEntry *entry = pack_store_find(store, relative);
    if (entry && !(entry->flags & PACK_STORE_DELETED)) {
        pack_store_unlock();
        return 0;
    }
    if (!entry) {
        entry = pack_store_insert(store, relative, 0, 0);
    }
    if (entry) {
        entry->flags = PACK_STORE_DIRECTORY;
        store->dirty = 1;
    }
    int commit = entry && !store->writing && !store->transaction;
    pack_store_unlock();
    return entry && (!commit || pack_store_commit(root));
}
int pack_store_record_file(const char *path, u32 bytes) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative || !pack_store_valid_entry(relative)) {
        return 1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store) {
        pack_store_unlock();
        return 1;
    }
    PackStoreEntry *entry = pack_store_find(store, relative);
    if (!entry) {
        entry = pack_store_insert(store, relative, 0, bytes);
    }
    if (entry) {
        entry->offset = 0;
        entry->bytes = bytes;
        entry->flags = PACK_STORE_PHYSICAL;
        store->dirty = 1;
        char parent[WT_FS_MAX_PATH];
        wt_fs_copy_text(parent, sizeof(parent), relative);
        for (u32 i = 0; parent[i]; i++) {
            if (parent[i] == '/') {
                parent[i] = 0;
                PackStoreEntry *directory = pack_store_find(store, parent);
                parent[i] = '/';
                if (directory) {
                    directory->flags |= PACK_STORE_PHYSICAL;
                }
            }
        }
    }
    int commit = entry && !store->transaction;
    pack_store_unlock();
    return entry && (!commit || pack_store_commit(root));
}
int pack_store_record_rename(const char *from, const char *to) {
    long long bytes;
    if (pack_store_applies(to) &&
        (!wt_fs_file_size(to, &bytes) || bytes > 0x7FFFFFFF || !pack_store_record_file(to, bytes))) {
        return 0;
    }
    return pack_store_delete(from) != 0;
}
int pack_store_remove_directory(const char *path) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative) {
        return -1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store) {
        pack_store_unlock();
        return -1;
    }
    PackStoreEntry *entry = pack_store_find(store, relative);
    if (!entry || (entry->flags & PACK_STORE_DELETED) || !(entry->flags & PACK_STORE_DIRECTORY)) {
        pack_store_unlock();
        return 0;
    }
    u32 length = text_len(relative);
    for (PackStoreEntry *child = store->entries; child; child = child->next) {
        if (!(child->flags & PACK_STORE_DELETED) && text_len(child->name) > length &&
            !__builtin_memcmp(child->name, relative, length) && child->name[length] == '/') {
            pack_store_unlock();
            return 0;
        }
    }
    int physical = (entry->flags & PACK_STORE_PHYSICAL) != 0;
    int commit = !store->transaction;
    entry->flags |= PACK_STORE_DELETED;
    store->dirty = 1;
    pack_store_unlock();
    if (!commit || pack_store_commit(root)) {
        if (physical) {
            return 2;
        } else {
            return 1;
        }
    } else {
        return 0;
    }
}
