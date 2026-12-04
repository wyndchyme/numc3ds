#include <atomic>
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_input_cache.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../util/console_model.h"
#include "../../../diagnostics/network_debug.h"

enum { CACHE_FILE_BYTES = 8192, CACHE_BUCKETS = 256 };

struct InputCacheEntry {
    InputCacheEntry *next;
    u32 hash, length, offset;
    char path[];
};
struct InputCache {
    InputCacheEntry *buckets[CACHE_BUCKETS];
    u32 bytes, files, hits, limit;
};
constinit static InputCache *cache{};
constinit static std::atomic_flag lock{};

static void acquire() {
    while (std::atomic_flag_test_and_set_explicit(&lock, std::memory_order_acquire)) {
        pack_work_sleep();
    }
}
static u32 path_hash(const char *path) {
    u32 hash = 2166136261u;
    while (*path) {
        hash = (hash ^ static_cast<u8>(*path++)) * 16777619u;
    }
    return hash;
}
static InputCacheEntry *find(const char *path, u32 length, u32 hash) {
    for (InputCacheEntry *entry = cache->buckets[hash % CACHE_BUCKETS]; entry; entry = entry->next) {
        if (entry->hash == hash && entry->length == length && streq(entry->path, path)) {
            return entry;
        }
    }
    return nullptr;
}
void pack_input_cache_begin() {
    if (cache) {
        return;
    }
    cache = static_cast<InputCache *>(s->host.heap_alloc(sizeof(*cache)));
    if (cache) {
        zero(cache, sizeof(*cache));
        cache->limit = console_is_old3ds() ? 256 * 1024 : 2 * 1024 * 1024;
    }
}
const u8 *pack_input_cache_find(const char *path, u32 bytes) {
    if (!cache || !bytes || bytes > CACHE_FILE_BYTES) {
        return nullptr;
    }
    u32 hash = path_hash(path);
    acquire();
    InputCacheEntry *entry = find(path, bytes, hash);
    if (entry) {
        cache->hits++;
    }
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
    return entry ? reinterpret_cast<const u8 *>(entry) + entry->offset : nullptr;
}
void pack_input_cache_store(const char *path, const void *bytes, u32 length) {
    if (!cache || !length || length > CACHE_FILE_BYTES) {
        return;
    }
    u32 name = text_len(path);
    /* small immutable textures avoid the most opens per byte kept in memory */
    if (name < 5 ||
        !((path[name - 5] == '.') && (path[name - 4] == '3') && (path[name - 3] == 'd' || path[name - 3] == 'D') &&
          (path[name - 2] == 's' || path[name - 2] == 'S') && (path[name - 1] == 't' || path[name - 1] == 'T'))) {
        return;
    }
    u32 hash = path_hash(path);
    u32 size = sizeof(InputCacheEntry) + name + 1 + length;
    acquire();
    if (!find(path, length, hash) && size <= cache->limit - cache->bytes) {
        InputCacheEntry *entry = static_cast<InputCacheEntry *>(s->host.heap_alloc(size));
        if (entry) {
            entry->hash = hash;
            entry->length = length;
            entry->offset = sizeof(*entry) + name + 1;
            cp(entry->path, path, name + 1);
            cp(reinterpret_cast<u8 *>(entry) + entry->offset, bytes, length);
            u32 bucket = hash % CACHE_BUCKETS;
            entry->next = cache->buckets[bucket];
            cache->buckets[bucket] = entry;
            cache->bytes += size;
            cache->files++;
        }
    }
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
}
void pack_input_cache_end() {
    if (!cache) {
        return;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_input_cache_startup_reads_reused(cache->files, cache->hits, cache->bytes));
    for (u32 i = 0; i < CACHE_BUCKETS; i++) {
        while (cache->buckets[i]) {
            InputCacheEntry *entry = cache->buckets[i];
            cache->buckets[i] = entry->next;
            s->host.heap_free(entry);
        }
    }
    s->host.heap_free(cache);
    cache = nullptr;
}
