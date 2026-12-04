#ifndef NUMC3DS_PACK_STORE_INTERNAL_H
#define NUMC3DS_PACK_STORE_INTERNAL_H
#include "pack_store.h"
/* holds a download-cache root, '/', a 64-character key and the terminator */
enum { PACK_STORE_ROOT_BYTES = 128 };
enum {
    PACK_STORE_BUCKETS = 1024,
    PACK_STORE_BUFFER = 65536,
    PACK_STORE_LIMIT = 8192,
    PACK_STORE_DELETED = 1,
    PACK_STORE_DIRECTORY = 2,
    PACK_STORE_PHYSICAL = 4,
    PACK_STORE_GENERATED = 8,
    PACK_STORE_PENDING = 16
};
struct PackStoreEntry {
    PackStoreEntry *next, *hash_next;
    u32 offset, bytes, hash, flags;
    char name[];
};
struct PackStore {
    PackStore *next;
    char root[PACK_STORE_ROOT_BYTES];
    PackStoreEntry *entries, **tail, *buckets[PACK_STORE_BUCKETS];
    WtFsFile data, generated_read, generated_write;
    u32 generated_bytes, generated_used, generated_active, generated_references, generated_failed;
    u32 bytes, offset, buffered, count, references, writing, dirty, transaction;
    u8 *buffer;
};
const char *pack_store_relative(const char *path, char root[PACK_STORE_ROOT_BYTES]);
PackStore *pack_store_load(const char *root);
PackStoreEntry *pack_store_find(PackStore *store, const char *name);
PackStoreEntry *pack_store_insert(PackStore *store, const char *name, u32 offset, u32 bytes);
int pack_store_mount();
void pack_store_lock();
void pack_store_unlock();
int pack_store_data_name(char *out, const char *root, const char *name);
/* call with the store lock held, these filenames bypass virtual entry bookkeeping */
int pack_store_index_recover(const char *root);
int pack_store_index_write(const char *root, const void *bytes, u32 length);
#define PACK_STORE_DATA ".numc3ds-pack.data"
#define PACK_STORE_GENERATED_DATA ".numc3ds-pack.generated"
#define PACK_STORE_INDEX ".numc3ds-pack.idx"
#define PACK_STORE_INDEX_PENDING PACK_STORE_INDEX ".new"
#define PACK_STORE_INDEX_BACKUP PACK_STORE_INDEX ".bak"
#endif
