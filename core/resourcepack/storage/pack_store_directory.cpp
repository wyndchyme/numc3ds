#include "pack_store_internal.h"
#include "../../state.h"

struct StoreDirectory {
    PackStore *store;
    PackStoreEntry *next;
    char relative[WT_FS_MAX_PATH];
};

int pack_store_directory(const char *path, WtFsDirectory *out) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || (*relative && !pack_store_valid_entry(relative))) {
        return -1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store) {
        pack_store_unlock();
        return -1;
    }
    PackStoreEntry *entry = *relative ? pack_store_find(store, relative) : nullptr;
    if (*relative && (!entry || (entry->flags & PACK_STORE_DELETED) || !(entry->flags & PACK_STORE_DIRECTORY))) {
        pack_store_unlock();
        return 0;
    }
    StoreDirectory *directory = static_cast<StoreDirectory *>(s->host.heap_alloc(sizeof(*directory)));
    if (!directory) {
        pack_store_unlock();
        return 0;
    }
    directory->store = store;
    directory->next = store->entries;
    if (!wt_fs_copy_text(directory->relative, sizeof(directory->relative), relative)) {
        s->host.heap_free(directory);
        pack_store_unlock();
        return 0;
    }
    store->references++;
    out->handle = directory;
    out->layout = directory;
    pack_store_unlock();
    return 1;
}
int pack_store_read_directory(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int capacity, int *count) {
    StoreDirectory *context = static_cast<StoreDirectory *>(directory->layout);
    *count = 0;
    u32 prefix = text_len(context->relative);
    pack_store_lock();
    while (*count < capacity && context->next) {
        PackStoreEntry *entry = context->next;
        context->next = entry->next;
        if (entry->flags & (PACK_STORE_DELETED | PACK_STORE_PENDING)) {
            continue;
        }
        const char *name = entry->name;
        if (prefix) {
            if (text_len(name) <= prefix || __builtin_memcmp(name, context->relative, prefix) || name[prefix] != '/') {
                continue;
            }
            name += prefix + 1;
        }
        int child = 1;
        for (const char *at = name; *at; at++) {
            if (*at == '/') {
                child = 0;
                break;
            }
        }
        if (child &&
            !wt_fs_entry_initialize(&entries[(*count)++], name, entry->bytes, entry->flags & PACK_STORE_DIRECTORY)) {
            pack_store_unlock();
            return 0;
        }
    }
    pack_store_unlock();
    return 1;
}
void pack_store_close_directory(void *context) {
    if (!context) {
        return;
    }
    StoreDirectory *directory = static_cast<StoreDirectory *>(context);
    pack_store_lock();
    directory->store->references--;
    pack_store_unlock();
    s->host.heap_free(directory);
}
