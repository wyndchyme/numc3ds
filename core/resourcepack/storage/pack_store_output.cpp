#include "pack_store_internal.h"
#include "../../state.h"

struct PackStoreOutput {
    PackStore *store;
    PackStoreEntry *entry;
    u32 written;
    int complete;
};

int pack_store_outputs_begin(const char *root, u32 bytes) {
    if (!bytes || bytes > 0x7FFFFFFF) {
        return 0;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store || store->writing || store->generated_bytes || !store->transaction) {
        pack_store_unlock();
        return 0;
    }
    char path[WT_FS_MAX_PATH];
    int ok = pack_store_data_name(path, root, PACK_STORE_GENERATED_DATA) && wt_fs_create_file(path, bytes) &&
             wt_fs_open_file(path, 1, &store->generated_write) && wt_fs_open_file(path, 0, &store->generated_read);
    if (ok) {
        store->generated_bytes = bytes;
        store->generated_active = 1;
        store->dirty = 1;
    } else {
        wt_fs_close_file(&store->generated_write);
        wt_fs_close_file(&store->generated_read);
    }
    pack_store_unlock();
    return ok;
}
int pack_store_output_open(const char *path, u32 bytes, PackStoreOutput **out) {
    *out = nullptr;
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative || !pack_store_valid_entry(relative)) {
        return -1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store || !store->generated_active) {
        pack_store_unlock();
        return -1;
    }
    PackStoreEntry *entry = pack_store_find(store, relative);
    if ((entry && !(entry->flags & PACK_STORE_DELETED)) || bytes > store->generated_bytes - store->generated_used) {
        pack_store_unlock();
        return 0;
    }
    PackStoreOutput *output = static_cast<PackStoreOutput *>(s->host.heap_alloc(sizeof(*output)));
    if (!entry && output) {
        entry = pack_store_insert(store, relative, store->generated_used, bytes);
    }
    if (!entry || !output) {
        if (output) {
            s->host.heap_free(output);
        }
        pack_store_unlock();
        return 0;
    }
    entry->offset = store->generated_used;
    entry->bytes = bytes;
    entry->flags = PACK_STORE_PENDING;
    store->generated_used += bytes;
    store->generated_references++;
    store->references++;
    output->store = store;
    output->entry = entry;
    output->written = output->complete = 0;
    *out = output;
    pack_store_unlock();
    return 1;
}
int pack_store_output_write(PackStoreOutput *output, u32 offset, const void *bytes, u32 count) {
    if (!output || output->complete || offset != output->written || count > output->entry->bytes - offset) {
        return 0;
    }
    pack_store_lock();
    u32 written;
    int ok = wt_fs_write_unflushed(&output->store->generated_write, static_cast<u64>(output->entry->offset) + offset,
                                   bytes, count, &written) &&
             written == count;
    if (ok) {
        output->written += count;
    }
    pack_store_unlock();
    return ok;
}
int pack_store_output_finish(PackStoreOutput *output) {
    if (!output || output->written != output->entry->bytes) {
        return 0;
    }
    pack_store_lock();
    output->complete = 1;
    output->entry->flags = PACK_STORE_GENERATED;
    output->store->dirty = 1;
    pack_store_unlock();
    return 1;
}
void pack_store_output_close(PackStoreOutput *output) {
    if (!output) {
        return;
    }
    pack_store_lock();
    if (!output->complete) {
        output->entry->flags = PACK_STORE_DELETED;
        output->store->generated_failed = 1;
    }
    output->store->references--;
    output->store->generated_references--;
    pack_store_unlock();
    s->host.heap_free(output);
}
int pack_store_outputs_finish(const char *root) {
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    int ok = store && store->generated_active && !store->generated_failed && !store->generated_references &&
             store->generated_used == store->generated_bytes && wt_fs_flush(&store->generated_write);
    if (ok) {
        wt_fs_close_file(&store->generated_write);
        store->generated_active = 0;
    }
    pack_store_unlock();
    return ok;
}
void pack_store_outputs_abort(const char *root) {
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (store && store->generated_active && !store->generated_references) {
        wt_fs_close_file(&store->generated_write);
        wt_fs_close_file(&store->generated_read);
        for (PackStoreEntry *entry = store->entries; entry; entry = entry->next) {
            if (entry->flags & (PACK_STORE_GENERATED | PACK_STORE_PENDING)) {
                entry->flags = PACK_STORE_DELETED;
            }
        }
        store->generated_bytes = store->generated_used = store->generated_active = store->generated_failed = 0;
        store->dirty = 1;
    }
    pack_store_unlock();
}
