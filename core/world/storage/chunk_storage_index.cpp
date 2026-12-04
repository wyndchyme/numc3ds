#include "world/storage/storage_views.h"
#include "chunk_storage_index.h"
#include "../../hook_manager.h"

constinit static NuMC3DS_Hook find_hook{}, assign_hook{}, load_hook{}, record_ctor_hook{};

static void *allocate(unsigned size) {
    return (reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector))(
        size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
}

static void release(void *memory) {
    reinterpret_cast<void (*)(void *)>(SEAM_GameHeap_freeIfNonNull)(memory);
}

static void lock_index(ChunkStorageIndex *index) {
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexLock)(index->mutex);
}

static void unlock_index(ChunkStorageIndex *index) {
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexUnlock)(index->mutex);
}

static unsigned lower_bound(const ChunkStorageIndex *index, ChunkStorageKey key) {
    unsigned begin = 0;
    unsigned end = index->count;
    while (begin < end) {
        unsigned middle = begin + (end - begin) / 2;
        const ChunkIndexRecord *record = &index->records[middle];
        if (record->key_low < key.low || (record->key_low == key.low && record->key_high < key.high)) {
            begin = middle + 1;
        } else {
            end = middle;
        }
    }
    return begin;
}

int chunk_storage_index_find(ChunkStorageIndex *index, ChunkStorageKey key, ChunkSlotMetadata *metadata) {
    *metadata = (ChunkSlotMetadata){{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu}};
    if (!index || index->failed) {
        return 0;
    }
    lock_index(index);
    unsigned position = lower_bound(index, key);
    int found = position < index->count && index->records[position].key_low == key.low &&
                index->records[position].key_high == key.high;
    if (found) {
        *metadata = index->records[position].metadata;
    }
    unlock_index(index);
    return found;
}

void chunk_storage_index_assign(ChunkStorageIndex *index, ChunkStorageKey key, const ChunkSlotMetadata *metadata) {
    lock_index(index);
    unsigned position = lower_bound(index, key);
    if (position < index->count && index->records[position].key_low == key.low &&
        index->records[position].key_high == key.high) {
        index->records[position].metadata = *metadata;
        unlock_index(index);
        return;
    }
    if (index->count == index->capacity) {
        unsigned capacity = index->capacity + index->capacity / 2 + 128;
        if (capacity <= index->capacity || capacity > 0x7FFFFFFFu / sizeof(ChunkIndexRecord)) {
            index->failed = 1;
            unlock_index(index);
            return;
        }
        ChunkIndexRecord *records = static_cast<ChunkIndexRecord *>(allocate(capacity * sizeof(*records)));
        if (!records) {
            index->failed = 1;
            unlock_index(index);
            return;
        }
        for (unsigned i = 0; i < index->count; i++) {
            records[i] = index->records[i];
        }
        release(index->records);
        index->records = records;
        index->capacity = capacity;
    }
    for (unsigned i = index->count; i > position; i--) {
        index->records[i] = index->records[i - 1];
    }
    index->records[position] = (ChunkIndexRecord){key.low, *metadata, key.high, {0, 0, 0}};
    ++index->count;
    unlock_index(index);
}

static void find_metadata(ChunkSlotMetadata *out, void *database, const u32 *low) {
    ChunkStorageIndex *index = static_cast<ChunkStorageIndex *>(static_cast<FixedSlotDatabaseView *>(database)->index);
    ChunkStorageKey key = {*low, index ? index->active_key_high : 0};
    chunk_storage_index_find(index, key, out);
}

static void assign_metadata(ChunkStorageIndex *index, const u32 *low, const ChunkSlotMetadata *metadata) {
    chunk_storage_index_assign(index, (ChunkStorageKey){*low, index->active_key_high}, metadata);
}

static void *allocate_index(u32, void *) {
    ChunkStorageIndex *index = static_cast<ChunkStorageIndex *>(allocate(sizeof(*index)));
    if (index) {
        *index = (ChunkStorageIndex){};
    }
    return index;
}

static void *construct_record(ChunkIndexRecord *record) {
    reinterpret_cast<void *(*)(void *)>(record_ctor_hook.trampoline)(record);
    record->key_high = 0;
    record->reserved[0] = record->reserved[1] = record->reserved[2] = 0;
    return record;
}

static ChunkStorageIndex *load_index(void *path) {
    u32 stream = reinterpret_cast<u32 (*)(void *)>(SEAM_FileStream_openRead)(path);
    ChunkStorageIndex *index = nullptr;
    u32 header[6];
    int opened = reinterpret_cast<int (*)(void *)>(SEAM_FileStream_isOpen)(&stream);
    if (!opened) {
        reinterpret_cast<ThisFn>(SEAM_FileStream_release)(&stream);
        return nullptr;
    }
    if (!reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_FileStream_read)(&stream, header, sizeof(header)) ||
        (header[0] != 1 && header[0] != 2) || (header[3] != 16 && header[3] != 32) ||
        header[1] > 0x7FFFFFFFu / sizeof(ChunkIndexRecord) - 128 || header[4] > 0x7FFFFFFFu / sizeof(u32) - 128) {
        goto close;
    }
    index = static_cast<ChunkStorageIndex *>(allocate_index(0, nullptr));
    if (!index) {
        goto close;
    }
    index->vtable = SEAM_ChunkStorageIndex_vtable;
    // Imported indexes can retain stale capacity fields, allocate for every serialized record
    index->count = header[1];
    index->capacity = header[1] + 128;
    index->dirty_count = header[4];
    index->dirty_capacity = header[4] + 128;
    index->mutex[2] = static_cast<u32>(-1);
    reinterpret_cast<ThisFn>(SEAM_SdkRecursiveMutex_init)(index->mutex);
    index->dirty_files = static_cast<u32 *>(allocate(index->dirty_capacity * sizeof(u32)));
    index->records = static_cast<ChunkIndexRecord *>(allocate(index->capacity * sizeof(ChunkIndexRecord)));
    if (!index->dirty_files || !index->records ||
        (index->dirty_count && !reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_FileStream_read)(
                                   &stream, index->dirty_files, index->dirty_count * sizeof(u32)))) {
        goto invalid;
    }
    for (unsigned i = 0; i < index->count; i++) {
        ChunkIndexRecord *record = &index->records[i];
        *record = (ChunkIndexRecord){};
        if (!reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_FileStream_read)(&stream, record, header[3])) {
            goto invalid;
        }
        if (header[0] == 1) {
            u8 *metadata = reinterpret_cast<u8 *>(&record->metadata);
            *reinterpret_cast<u16 *>(metadata + 6) = metadata[4] ? metadata[4] : 256;
            metadata[4] = 0xFF;
        }
        record->metadata.words[2] |= 0x80000000u;
        if (i &&
            (record->key_low < index->records[i - 1].key_low || (record->key_low == index->records[i - 1].key_low &&
                                                                 record->key_high <= index->records[i - 1].key_high))) {
            goto invalid;
        }
    }
    goto close;
invalid:
    release(index->dirty_files);
    release(index->records);
    release(index);
    index = nullptr;
close:
    reinterpret_cast<ThisFn>(SEAM_FileStream_close)(&stream);
    return index;
}

int chunk_storage_index_install() {
    int result =
        hook_install_pair(&find_hook, SEAM_FixedSlotStorageDB_lookupMeta, find_metadata, 0xE92D47F0u, 0xE1A06002u);
    if (!result) {
        result =
            hook_install_pair(&assign_hook, SEAM_ChunkStorageIndex_assign, assign_metadata, 0xE92D5FF0u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_pair(&load_hook, SEAM_ChunkStorageIndex_load, load_index, 0xE92D4070u, 0xE1A06000u);
    }
    if (!result) {
        result = hook_install_pair(&record_ctor_hook, SEAM_ChunkStorageIndex_recordCtor, construct_record, 0xE59F3030u,
                                   0xE52D4004u);
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_ChunkStorageIndex_allocateCall, 0xEBE4F530u,
                                         reinterpret_cast<u32>(allocate_index));
    }
    return result;
}
