#include "pack_geometry_cache.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

enum {
    GEOMETRY_ENTRY_LIMIT = 4096,
    GEOMETRY_BUFFER_RECORDS = 1024,
    GEOMETRY_RETAIN_BYTES = 2 * 1024 * 1024,
    GEOMETRY_RETAIN_RECORDS = 32
};

struct GeometryFileHeader {
    u32 entry_count;
    u32 rectangle_count;
};

struct GeometryFileEntry {
    u32 hash;
    u32 first_rectangle;
    u32 rectangle_count;
};

static_assert(sizeof(GeometryFileHeader) == 8, "Geometry cache header");
static_assert(sizeof(GeometryFileEntry) == 12, "Geometry cache entry");
static_assert(sizeof(PackGeometryRectangle) == 24, "Geometry rectangle");

struct GeometryRecords {
    GeometryRecords *next;
    u32 count;
    PackGeometryRectangle records[GEOMETRY_RETAIN_RECORDS];
};

struct GeometryCacheEntry {
    u32 hash;
    u32 source;
    u32 first_rectangle;
    u32 rectangle_count;
    GeometryRecords *records, *tail;
    int retained;
    int measured;
};

struct PackGeometryCache {
    char path[WT_FS_MAX_PATH];
    GeometryCacheEntry *entries;
    u32 entry_count;
    u32 entry_index;
    u32 rectangle_count;
    u32 file_offset;
    u32 buffered;
    u32 retained_bytes;
    PackGeometryRectangle buffer[GEOMETRY_BUFFER_RECORDS];
    PackGeometryLoadFn load;
    void *context;
    WtFsFile file;
    int writing;
    int created;
    int complete;
    int failed;
};

static int write_bytes(PackGeometryCache *cache, const void *bytes, u32 length) {
    u32 written;
    if (!wt_fs_write_unflushed(&cache->file, cache->file_offset, bytes, length, &written) || written != length) {
        return 0;
    }
    cache->file_offset += length;
    return 1;
}

static int flush_rectangles(PackGeometryCache *cache) {
    u32 bytes = cache->buffered * sizeof(PackGeometryRectangle);
    if (bytes && !write_bytes(cache, cache->buffer, bytes)) {
        return 0;
    }
    cache->buffered = 0;
    return 1;
}

static int emit_rectangle(void *context, const PackGeometryRectangle *rectangle) {
    PackGeometryCache *cache = static_cast<PackGeometryCache *>(context);
    cache->buffer[cache->buffered] = *rectangle;
    cache->buffered++;
    return cache->buffered < GEOMETRY_BUFFER_RECORDS || flush_rectangles(cache);
}

static void release_records(PackGeometryCache *cache, GeometryCacheEntry *entry) {
    while (entry->records) {
        GeometryRecords *next = entry->records->next;
        s->host.heap_free(entry->records);
        entry->records = next;
        cache->retained_bytes -= sizeof(GeometryRecords);
    }
    entry->tail = nullptr;
}

/* keep measured records within the fixed cache budget, larger entries use native two-pass allocation */
static int retain_rectangle(void *context, const PackGeometryRectangle *rectangle) {
    PackGeometryCache *cache = static_cast<PackGeometryCache *>(context);
    GeometryCacheEntry *entry = &cache->entries[cache->entry_index];
    if (!entry->retained) {
        return 1;
    }
    if (!entry->tail || entry->tail->count == GEOMETRY_RETAIN_RECORDS) {
        GeometryRecords *records = static_cast<GeometryRecords *>(
            cache->retained_bytes + sizeof(*records) <= GEOMETRY_RETAIN_BYTES ? s->host.heap_alloc(sizeof(*records))
                                                                              : nullptr);
        if (!records) {
            release_records(cache, entry);
            entry->retained = 0;
            return 1;
        }
        records->next = nullptr;
        records->count = 0;
        if (entry->tail) {
            entry->tail->next = records;
        } else {
            entry->records = records;
        }
        entry->tail = records;
        cache->retained_bytes += sizeof(*records);
    }
    entry->tail->records[entry->tail->count++] = *rectangle;
    return 1;
}

PackGeometryCache *pack_geometry_cache_begin(const char *path, const u32 *hashes, u32 count, PackGeometryLoadFn load,
                                             void *context) {
    if (!path || !hashes || !count || count > GEOMETRY_ENTRY_LIMIT || !load) {
        return nullptr;
    }
    PackGeometryCache *cache;
    cache = static_cast<PackGeometryCache *>(s->host.heap_alloc(sizeof(*cache)));
    if (!cache) {
        return nullptr;
    }
    zero(cache, sizeof(*cache));
    cache->entries = static_cast<GeometryCacheEntry *>(s->host.heap_alloc(count * sizeof(*cache->entries)));
    if (!cache->entries || !wt_fs_copy_text(cache->path, sizeof(cache->path), path)) {
        pack_geometry_cache_close(cache);
        return nullptr;
    }
    cache->load = load;
    cache->context = context;
    cache->entry_count = count;
    for (u32 index = 0; index < count; index++) {
        GeometryCacheEntry entry = {hashes[index], index, 0, 0, nullptr, nullptr, 0, 0};
        u32 destination = index;
        while (destination && cache->entries[destination - 1].hash > entry.hash) {
            cache->entries[destination] = cache->entries[destination - 1];
            destination--;
        }
        cache->entries[destination] = entry;
    }
    for (u32 index = 1; index < count; index++) {
        if (cache->entries[index - 1].hash == cache->entries[index].hash) {
            pack_geometry_cache_close(cache);
            return nullptr;
        }
    }
    return cache;
}

static int prepare_file(PackGeometryCache *cache) {
    GeometryFileHeader header = {cache->entry_count, cache->rectangle_count};
    GeometryFileEntry table[64];
    u32 index_bytes = cache->entry_count * sizeof(GeometryFileEntry);
    u32 file_bytes = sizeof(GeometryFileHeader) + index_bytes + cache->rectangle_count * sizeof(PackGeometryRectangle);
    u32 first = 0;
    for (u32 i = 0; i < cache->entry_count; i++) {
        cache->entries[i].first_rectangle = first;
        first += cache->entries[i].rectangle_count;
    }
    if ((wt_fs_exists(cache->path, nullptr) && !wt_fs_delete_file(cache->path)) ||
        !wt_fs_create_file(cache->path, file_bytes)) {
        return 0;
    }
    cache->created = 1;
    if (!wt_fs_open_file(cache->path, 1, &cache->file) || !write_bytes(cache, &header, sizeof(header))) {
        return 0;
    }
    for (u32 index = 0; index < cache->entry_count;) {
        u32 count = cache->entry_count - index;
        if (count > 64) {
            count = 64;
        }
        for (u32 item = 0; item < count; item++) {
            GeometryCacheEntry *entry = &cache->entries[index + item];
            table[item].hash = entry->hash;
            table[item].first_rectangle = entry->first_rectangle;
            table[item].rectangle_count = entry->rectangle_count;
        }
        if (!write_bytes(cache, table, count * sizeof(*table))) {
            return 0;
        }
        index += count;
    }
    cache->writing = 1;
    cache->entry_index = 0;
    return 1;
}

static int measure_texture(PackGeometryCache *cache, GeometryCacheEntry *entry, const PackTexture *texture) {
    entry->retained = 1;
    u32 count;
    if (!pack_geometry_generate(texture, retain_rectangle, cache, &count)) {
        return 0;
    }
    u32 maximum = (0x7FFFFFFFu - sizeof(GeometryFileHeader) - cache->entry_count * sizeof(GeometryFileEntry)) /
                  sizeof(PackGeometryRectangle);
    if (count > maximum - cache->rectangle_count) {
        return 0;
    }
    entry->rectangle_count = count;
    entry->measured = 1;
    cache->rectangle_count += count;
    return 1;
}

int pack_geometry_cache_measure_texture(PackGeometryCache *cache, u32 source_index, const PackTexture *texture) {
    if (!cache || cache->writing || cache->failed) {
        return 0;
    }
    for (u32 i = 0; i < cache->entry_count; i++) {
        GeometryCacheEntry *entry = &cache->entries[i];
        if (entry->source != source_index) {
            continue;
        }
        if (entry->measured) {
            return 0;
        }
        u32 previous = cache->entry_index;
        cache->entry_index = i;
        int success = measure_texture(cache, entry, texture);
        cache->entry_index = previous;
        if (!success) {
            cache->failed = 1;
        }
        return success;
    }
    return 0;
}

int pack_geometry_cache_step(PackGeometryCache *cache) {
    PackTexture texture = {};
    u32 count = 0;
    if (!cache || cache->failed) {
        return -1;
    }
    if (cache->complete) {
        return 1;
    }
    if (cache->entry_index == cache->entry_count) {
        if (!cache->writing) {
            if (!prepare_file(cache)) {
                goto failure;
            }
            return 0;
        }
        if (!flush_rectangles(cache) || !wt_fs_flush(&cache->file)) {
            goto failure;
        }
        wt_fs_close_file(&cache->file);
        cache->complete = 1;
        return 1;
    }
    GeometryCacheEntry *entry;
    entry = &cache->entries[cache->entry_index];
    if (!cache->writing && entry->measured) {
        cache->entry_index++;
        return 0;
    }
    int success;
    success = 1;
    if (cache->writing && entry->retained) {
        for (GeometryRecords *records = entry->records; records && success; records = records->next) {
            for (u32 i = 0; i < records->count && success; i++) {
                success = emit_rectangle(cache, &records->records[i]);
                count++;
            }
        }
        release_records(cache, entry);
    } else {
        success = cache->load(cache->context, entry->source, &texture);
        if (success) {
            success = cache->writing ? pack_geometry_generate(&texture, emit_rectangle, cache, &count)
                                     : measure_texture(cache, entry, &texture);
        }
    }
    pack_texture_release(&texture);
    if (!success) {
        goto failure;
    }
    if (cache->writing) {
        if (count != entry->rectangle_count) {
            goto failure;
        }
    }
    cache->entry_index++;
    return 0;
failure:
    cache->failed = 1;
    wt_fs_close_file(&cache->file);
    return -1;
}

void pack_geometry_cache_close(PackGeometryCache *cache) {
    if (cache) {
        wt_fs_close_file(&cache->file);
        if (cache->created && !cache->complete) {
            wt_fs_delete_file(cache->path);
        }
        if (cache->entries) {
            for (u32 i = 0; i < cache->entry_count; i++) {
                release_records(cache, &cache->entries[i]);
            }
            s->host.heap_free(cache->entries);
        }
        s->host.heap_free(cache);
    }
}
