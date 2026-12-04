#include <atomic>
#include "pack_store_internal.h"
#include "../../state.h"
#include "../pack_work.h"
#include "../download/pack_crc32.h"
#include "../pack_storage_cache.h"

constinit static PackStore *stores{};
constinit static std::atomic_flag store_lock{};
enum { PACK_STORE_INDEX_MAX_BYTES = 4 * 1024 * 1024 };
struct StoreHeader {
    u32 magic, revision, count, bytes, generated_bytes, length, crc;
};
struct StoreRecord {
    u32 offset, bytes, length, flags;
};

static_assert(sizeof(StoreHeader) == 28, "Pack index header layout");
static_assert(sizeof(StoreRecord) == 16, "Pack index record layout");

void pack_store_lock() {
    while (std::atomic_flag_test_and_set_explicit(&store_lock, std::memory_order_acquire)) {
        pack_work_sleep();
    }
}
void pack_store_unlock() {
    std::atomic_flag_clear_explicit(&store_lock, std::memory_order_release);
}
static u32 hash_name(const char *name) {
    u32 hash = 2166136261u;
    while (*name) {
        hash = (hash ^ static_cast<u8>(*name++)) * 16777619u;
    }
    return hash;
}
const char *pack_store_relative(const char *path, char root[PACK_STORE_ROOT_BYTES]) {
    const char *entry = pack_storage_cache_entry(PACK_STORAGE_DOWNLOADS, path);
    u32 start = entry ? static_cast<u32>(entry - path) : 0;
    if (!entry || text_len(path) < start + 64) {
        return nullptr;
    }
    for (u32 i = 0; i < 64; i++) {
        char c = path[start + i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return nullptr;
        }
    }
    const char *end = path + start + 64;
    if ((*end && *end != '/') || end - path >= PACK_STORE_ROOT_BYTES) {
        return nullptr;
    }
    if (root) {
        cp(root, path, end - path);
        root[end - path] = 0;
    }
    return *end ? end + 1 : end;
}
int pack_store_applies(const char *path) {
    return pack_store_relative(path, nullptr) != nullptr;
}
int pack_store_entry_path(const char *path) {
    const char *relative = pack_store_relative(path, nullptr);
    return relative && *relative && pack_store_valid_entry(relative);
}
int pack_store_valid_entry(const char *path) {
    if (!wt_fs_validate_relative(path) || text_len(path) >= WT_FS_MAX_PATH) {
        return 0;
    }
    for (const char *part = path; *part;) {
        const char *end = part;
        while (*end && *end != '/') {
            end++;
        }
        u32 n = end - part;
        if ((n == sizeof(PACK_STORE_DATA) - 1 && !__builtin_memcmp(part, PACK_STORE_DATA, n)) ||
            (n == sizeof(PACK_STORE_INDEX) - 1 && !__builtin_memcmp(part, PACK_STORE_INDEX, n)) ||
            (n == sizeof(PACK_STORE_INDEX_PENDING) - 1 && !__builtin_memcmp(part, PACK_STORE_INDEX_PENDING, n)) ||
            (n == sizeof(PACK_STORE_INDEX_BACKUP) - 1 && !__builtin_memcmp(part, PACK_STORE_INDEX_BACKUP, n)) ||
            (n == sizeof(PACK_STORE_GENERATED_DATA) - 1 && !__builtin_memcmp(part, PACK_STORE_GENERATED_DATA, n))) {
            return 0;
        }
        part = *end ? end + 1 : end;
    }
    return 1;
}
int pack_store_data_name(char *out, const char *root, const char *name) {
    return wt_fs_join(out, WT_FS_MAX_PATH, root, name);
}
PackStoreEntry *pack_store_find(PackStore *store, const char *name) {
    u32 hash = hash_name(name);
    for (PackStoreEntry *entry = store->buckets[hash % PACK_STORE_BUCKETS]; entry; entry = entry->hash_next) {
        if (entry->hash == hash && streq(entry->name, name)) {
            return entry;
        }
    }
    return nullptr;
}
PackStoreEntry *pack_store_insert(PackStore *store, const char *name, u32 offset, u32 bytes) {
    if (store->count >= PACK_STORE_LIMIT || !pack_store_valid_entry(name) || pack_store_find(store, name)) {
        return nullptr;
    }
    PackStoreEntry *entry = static_cast<PackStoreEntry *>(s->host.heap_alloc(sizeof(*entry) + text_len(name) + 1));
    if (!entry) {
        return nullptr;
    }
    zero(entry, sizeof(*entry));
    entry->hash = hash_name(name);
    entry->offset = offset;
    entry->bytes = bytes;
    cp(entry->name, name, text_len(name) + 1);
    *store->tail = entry;
    store->tail = &entry->next;
    u32 bucket = entry->hash % PACK_STORE_BUCKETS;
    entry->hash_next = store->buckets[bucket];
    store->buckets[bucket] = entry;
    store->count++;
    return entry;
}
static void free_store(PackStore *store) {
    wt_fs_close_file(&store->data);
    wt_fs_close_file(&store->generated_read);
    wt_fs_close_file(&store->generated_write);
    while (store->entries) {
        PackStoreEntry *next = store->entries->next;
        s->host.heap_free(store->entries);
        store->entries = next;
    }
    if (store->buffer) {
        s->host.heap_free(store->buffer);
    }
    s->host.heap_free(store);
}
static int reserve_store() {
    u32 count = 0;
    for (PackStore *store = stores; store; store = store->next) {
        count++;
    }
    if (count < 8) {
        return 1;
    }
    for (PackStore **at = &stores; *at; at = &(*at)->next) {
        PackStore *store = *at;
        if (!store->references && !store->writing && !store->transaction && !store->dirty) {
            *at = store->next;
            free_store(store);
            return 1;
        }
    }
    return 1;
}
static PackStore *allocate_store(const char *root) {
    if (!reserve_store()) {
        return nullptr;
    }
    PackStore *store = static_cast<PackStore *>(s->host.heap_alloc(sizeof(*store)));
    if (!store) {
        return nullptr;
    }
    zero(store, sizeof(*store));
    store->tail = &store->entries;
    if (!wt_fs_copy_text(store->root, sizeof(store->root), root)) {
        free_store(store);
        return nullptr;
    }
    return store;
}
PackStore *pack_store_load(const char *root) {
    for (PackStore *store = stores; store; store = store->next) {
        if (streq(root, store->root)) {
            return store;
        }
    }
    char path[WT_FS_MAX_PATH];
    WtFsFile index = {};
    long long size;
    if (!pack_store_index_recover(root) || !pack_store_data_name(path, root, PACK_STORE_INDEX) ||
        !wt_fs_file_size(path, &size) || size < sizeof(StoreHeader) || size > PACK_STORE_INDEX_MAX_BYTES ||
        !wt_fs_open_file(path, 0, &index)) {
        return nullptr;
    }
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(size));
    u32 read;
    int ok = bytes && wt_fs_read(&index, 0, bytes, size, &read) && read == size;
    wt_fs_close_file(&index);
    PackStore *store = ok ? allocate_store(root) : nullptr;
    if (store) {
        StoreHeader header;
        cp(&header, bytes, sizeof(header));
        ok = header.magic == 0x53504D4Eu && header.revision == 3 && header.count <= PACK_STORE_LIMIT &&
             header.length == static_cast<u32>(size) && header.bytes <= 0x7FFFFFFF &&
             header.generated_bytes <= 0x7FFFFFFF &&
             ~pack_crc32_update(~0u, bytes + sizeof(header), size - sizeof(header)) == header.crc;
        store->bytes = header.bytes;
        store->generated_bytes = header.generated_bytes;
        u32 at = sizeof(header);
        for (u32 i = 0; ok && i < header.count; i++) {
            StoreRecord record;
            if (static_cast<u32>(size) - at < sizeof(record)) {
                ok = 0;
                break;
            }
            cp(&record, bytes + at, sizeof(record));
            at += sizeof(record);
            ok = record.length && record.length <= WT_FS_MAX_PATH && record.length <= static_cast<u32>(size) - at &&
                 bytes[at + record.length - 1] == 0 &&
                 text_len(reinterpret_cast<char *>(bytes) + at) == record.length - 1 &&
                 !(record.flags & ~(PACK_STORE_DIRECTORY | PACK_STORE_PHYSICAL | PACK_STORE_GENERATED)) &&
                 (!(record.flags & PACK_STORE_DIRECTORY) || !record.bytes) &&
                 (!(record.flags & PACK_STORE_GENERATED) ||
                  !(record.flags & (PACK_STORE_DIRECTORY | PACK_STORE_PHYSICAL))) &&
                 ((record.flags & (PACK_STORE_DIRECTORY | PACK_STORE_PHYSICAL)) ||
                  ((record.flags & PACK_STORE_GENERATED)
                       ? (record.offset <= header.generated_bytes &&
                          record.bytes <= header.generated_bytes - record.offset)
                       : (record.offset <= header.bytes && record.bytes <= header.bytes - record.offset)));
            if (ok) {
                PackStoreEntry *entry =
                    pack_store_insert(store, reinterpret_cast<char *>(bytes) + at, record.offset, record.bytes);
                ok = entry != nullptr;
                if (entry) {
                    entry->flags = record.flags;
                }
            }
            at += record.length;
        }
        ok = ok && at == static_cast<u32>(size) && pack_store_data_name(path, root, PACK_STORE_DATA) &&
             wt_fs_file_size(path, &size) && size == header.bytes && wt_fs_open_file(path, 0, &store->data);
        if (ok && header.generated_bytes) {
            ok = pack_store_data_name(path, root, PACK_STORE_GENERATED_DATA) && wt_fs_file_size(path, &size) &&
                 size == header.generated_bytes && wt_fs_open_file(path, 0, &store->generated_read);
        }
        if (!ok) {
            free_store(store);
            store = nullptr;
        }
    }
    if (bytes) {
        s->host.heap_free(bytes);
    }
    if (store) {
        store->next = stores;
        stores = store;
    }
    return store;
}
int pack_store_available(const char *root) {
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    int ready = store && !store->writing;
    pack_store_unlock();
    return ready;
}
int pack_store_path(char *out, u32 capacity, const char *logical) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(logical, root);
    if (!relative || !*relative || !pack_store_valid_entry(relative)) {
        return wt_fs_copy_text(out, capacity, logical);
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    PackStoreEntry *entry = store ? pack_store_find(store, relative) : nullptr;
    int packed = entry && (entry->flags == 0 || entry->flags == PACK_STORE_GENERATED);
    int directory = entry && !(entry->flags & PACK_STORE_DELETED) && (entry->flags & PACK_STORE_DIRECTORY);
    pack_store_unlock();
    if (directory) {
        return 0;
    }
    if (!packed) {
        return wt_fs_copy_text(out, capacity, logical);
    }
    if (!pack_store_mount()) {
        return 0;
    }
    char virtual_root[80];
    cp(virtual_root, "numpack:/", 9);
    cp(virtual_root + 9, pack_storage_cache_entry(PACK_STORAGE_DOWNLOADS, root), 65);
    return wt_fs_join(out, capacity, virtual_root, relative);
}
int pack_store_logical(char *out, u32 capacity, const char *path) {
    if (!path || text_len(path) < 74 || __builtin_memcmp(path, "numpack:/", 9)) {
        return wt_fs_copy_text(out, capacity, path);
    }
    char key[65];
    char root[PACK_STORE_ROOT_BYTES];
    cp(key, path + 9, 64);
    key[64] = 0;
    if (path[73] != '/' || !wt_fs_join(root, sizeof(root), pack_storage_cache_root(PACK_STORAGE_DOWNLOADS), key) ||
        !pack_store_applies(root)) {
        return 0;
    }
    return wt_fs_join(out, capacity, root, path + 74);
}
PackStore *pack_store_begin(const char *root, u32 bytes) {
    if (!pack_store_applies(root) || bytes > 0x7FFFFFFF || !pack_store_forget(root)) {
        return nullptr;
    }
    pack_store_lock();
    PackStore *store = allocate_store(root);
    pack_store_unlock();
    char path[WT_FS_MAX_PATH];
    if (!store) {
        return nullptr;
    }
    store->buffer = static_cast<u8 *>(s->host.heap_alloc(PACK_STORE_BUFFER));
    store->bytes = bytes;
    store->writing = 1;
    store->transaction = 1;
    store->dirty = 1;
    if (!store->buffer || !pack_store_data_name(path, root, PACK_STORE_DATA) || !wt_fs_create_file(path, bytes) ||
        !wt_fs_open_file(path, 1, &store->data)) {
        free_store(store);
        return nullptr;
    }
    pack_store_lock();
    store->next = stores;
    stores = store;
    pack_store_unlock();
    return store;
}
int pack_store_add(PackStore *store, const char *relative, u32 bytes) {
    if (!store || !store->writing || bytes > store->bytes - store->offset) {
        return 0;
    }
    pack_store_lock();
    int ok = pack_store_valid_entry(relative);
    char parent[WT_FS_MAX_PATH];
    if (!wt_fs_copy_text(parent, sizeof(parent), relative)) {
        ok = 0;
    }
    for (u32 i = 0; ok && parent[i]; i++) {
        if (parent[i] == '/') {
            parent[i] = 0;
            PackStoreEntry *entry = pack_store_find(store, parent);
            parent[i] = '/';
            if (entry && entry->flags != PACK_STORE_DIRECTORY) {
                ok = 0;
            }
        }
    }
    ok = ok && pack_store_insert(store, relative, store->offset, bytes) != nullptr;
    pack_store_unlock();
    return ok;
}
static int flush_buffer(PackStore *store) {
    if (!store->buffered) {
        return 1;
    }
    u32 written;
    if (!wt_fs_write_unflushed(&store->data, store->offset - store->buffered, store->buffer, store->buffered,
                               &written) ||
        written != store->buffered) {
        return 0;
    }
    store->buffered = 0;
    return 1;
}
int pack_store_write(PackStore *store, const void *bytes, u32 count) {
    if (!store || !store->writing || count > store->bytes - store->offset) {
        return 0;
    }
    const u8 *input = static_cast<const u8 *>(bytes);
    while (count) {
        u32 n = PACK_STORE_BUFFER - store->buffered;
        if (n > count) {
            n = count;
        }
        cp(store->buffer + store->buffered, input, n);
        store->buffered += n;
        store->offset += n;
        input += n;
        count -= n;
        if (store->buffered == PACK_STORE_BUFFER && !flush_buffer(store)) {
            return 0;
        }
    }
    return 1;
}
int pack_store_commit(const char *root) {
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (!store || store->writing || store->generated_active) {
        pack_store_unlock();
        return 0;
    }
    if (!store->dirty) {
        pack_store_unlock();
        return 1;
    }
    u32 length = sizeof(StoreHeader);
    u32 count = 0;
    for (PackStoreEntry *entry = store->entries; entry; entry = entry->next) {
        if (!(entry->flags & PACK_STORE_DELETED)) {
            u32 record_bytes = sizeof(StoreRecord) + text_len(entry->name) + 1;
            if (record_bytes > PACK_STORE_INDEX_MAX_BYTES - length) {
                pack_store_unlock();
                return 0;
            }
            length += record_bytes;
            count++;
        }
    }
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(length));
    int ok = bytes != nullptr;
    if (bytes) {
        StoreHeader header = {0x53504D4Eu, 3, count, store->bytes, store->generated_bytes, length, 0};
        u32 at = sizeof(header);
        for (PackStoreEntry *entry = store->entries; entry; entry = entry->next) {
            if (!(entry->flags & PACK_STORE_DELETED)) {
                StoreRecord record = {entry->offset, entry->bytes, text_len(entry->name) + 1, entry->flags};
                cp(bytes + at, &record, sizeof(record));
                at += sizeof(record);
                cp(bytes + at, entry->name, record.length);
                at += record.length;
            }
        }
        header.crc = ~pack_crc32_update(~0u, bytes + sizeof(header), length - sizeof(header));
        cp(bytes, &header, sizeof(header));
        ok = pack_store_index_write(root, bytes, length);
        s->host.heap_free(bytes);
        if (ok) {
            store->dirty = 0;
        }
    }
    pack_store_unlock();
    return ok;
}
int pack_store_finish(PackStore *store) {
    if (!store || store->offset != store->bytes || !flush_buffer(store) || !wt_fs_flush(&store->data)) {
        return 0;
    }
    wt_fs_close_file(&store->data);
    s->host.heap_free(store->buffer);
    store->buffer = nullptr;
    store->writing = 0;
    char path[WT_FS_MAX_PATH];
    return pack_store_data_name(path, store->root, PACK_STORE_DATA) && wt_fs_open_file(path, 0, &store->data) &&
           pack_store_commit(store->root);
}
void pack_store_abort(PackStore *store) {
    if (store) {
        char root[PACK_STORE_ROOT_BYTES];
        wt_fs_copy_text(root, sizeof(root), store->root);
        (void)pack_store_forget(root);
    }
}
int pack_store_seal(const char *root) {
    if (!pack_store_commit(root)) {
        return 0;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (store) {
        store->transaction = 0;
    }
    pack_store_unlock();
    return store != nullptr;
}
int pack_store_delete(const char *path) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative || !pack_store_valid_entry(relative)) {
        return -1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    PackStoreEntry *entry = store ? pack_store_find(store, relative) : nullptr;
    int found = entry && !(entry->flags & (PACK_STORE_DELETED | PACK_STORE_DIRECTORY));
    int physical = found && (entry->flags & PACK_STORE_PHYSICAL);
    int commit = found && !store->transaction;
    if (found) {
        entry->flags |= PACK_STORE_DELETED;
        store->dirty = 1;
    }
    pack_store_unlock();
    if (found) {
        if (!commit || pack_store_commit(root)) {
            if (physical) {
                return 2;
            } else {
                return 1;
            }
        } else {
            return 0;
        }
    } else {
        return -1;
    }
}
int pack_store_rename(const char *from, const char *to) {
    char virtual_path[WT_FS_MAX_PATH];
    if (!pack_store_path(virtual_path, sizeof(virtual_path), from)) {
        return 0;
    }
    if (streq(virtual_path, from)) {
        return -1;
    }
    if (streq(from, to)) {
        return 1;
    }
    if (wt_fs_exists(to, nullptr)) {
        return 0;
    }
    WtFsFile input = {}, output = {};
    u32 read, written;
    u8 *buffer = static_cast<u8 *>(s->host.heap_alloc(PACK_STORE_BUFFER));
    int created = 0;
    long long bytes;
    int ok = buffer && wt_fs_open_file(from, 0, &input) && wt_fs_get_file_size(&input, &bytes);
    if (ok) {
        created = ok = wt_fs_create_file(to, bytes);
    }
    if (ok) {
        ok = wt_fs_open_file(to, 1, &output);
    }
    for (u32 offset = 0; ok && offset < static_cast<u32>(bytes);) {
        u32 count = static_cast<u32>(bytes) - offset;
        if (count > PACK_STORE_BUFFER) {
            count = PACK_STORE_BUFFER;
        }
        ok = wt_fs_read(&input, offset, buffer, count, &read) && read == count &&
             wt_fs_write_unflushed(&output, offset, buffer, count, &written) && written == count;
        offset += count;
    }
    if (ok) {
        ok = wt_fs_flush(&output);
    }
    wt_fs_close_file(&input);
    wt_fs_close_file(&output);
    if (buffer) {
        s->host.heap_free(buffer);
    }
    if (ok) {
        ok = pack_store_delete(from) == 1;
    }
    if (!ok && created) {
        (void)wt_fs_delete_file(to);
    }
    return ok;
}
int pack_store_remove_tree(const char *path) {
    char root[PACK_STORE_ROOT_BYTES];
    const char *relative = pack_store_relative(path, root);
    if (!relative || !*relative) {
        return 1;
    }
    pack_store_lock();
    PackStore *store = pack_store_load(root);
    if (store && store->references) {
        pack_store_unlock();
        return 0;
    }
    u32 length = text_len(relative);
    int changed = 0;
    int commit = 0;
    int physical = 0;
    if (store) {
        for (PackStoreEntry *entry = store->entries; entry; entry = entry->next) {
            if (text_len(entry->name) < length || __builtin_memcmp(entry->name, relative, length) ||
                (entry->name[length] && entry->name[length] != '/')) {
                continue;
            }
            if (streq(entry->name, relative)) {
                physical = (entry->flags & PACK_STORE_PHYSICAL) != 0;
            }
            entry->flags |= PACK_STORE_DELETED;
            changed = 1;
        }
        if (changed) {
            store->dirty = 1;
            commit = !store->transaction;
        }
    }
    pack_store_unlock();
    if (commit && !pack_store_commit(root)) {
        return 0;
    }
    if (changed) {
        if (physical) {
            return 3;
        } else {
            return 2;
        }
    } else {
        return 1;
    }
}
int pack_store_forget(const char *root) {
    pack_store_lock();
    for (PackStore **at = &stores; *at;) {
        PackStore *store = *at;
        u32 length = text_len(root);
        if (streq(store->root, root) || (text_len(store->root) > length &&
                                         !__builtin_memcmp(store->root, root, length) && store->root[length] == '/')) {
            if (store->references) {
                pack_store_unlock();
                return 0;
            }
            *at = store->next;
            free_store(store);
        } else {
            at = &store->next;
        }
    }
    pack_store_unlock();
    return 1;
}
