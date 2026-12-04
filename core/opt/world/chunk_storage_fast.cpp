#include "world/storage/storage_views.h"

#include "chunk_storage_fast.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../world/storage/fixed_slot_record.h"
#include "../../world/storage/fixed_slot_buffer.h"
#include "../../../diagnostics/world_save_decisions.h"

enum {
    CHUNK_RECORD_DIMENSION = 12,
    DATABASE_CACHED_SLOT_ID = 164,
};

enum {
    FIXED_SLOT_DB_VTBL_READ_SLOT = 19,
    FIXED_SLOT_DB_VTBL_RELEASE_SLOT = 20,
};

enum {
    CHUNK_RECORD_CACHE_SIZE = 8,
    SECTOR_LRU_CAPACITY = 8,
    SECTOR_LRU_MAX_SLOT_SIZE = 8192,
};

struct ChunkRecordMruEntry {
    void *map;
    u32 key;
    void *val_ptr;
};

struct SectorLruEntry {
    u32 valid;
    void *storage_ptr;
    u16 slot_file_index;
    u16 block_offset;
    u32 slot_size;
    u32 lru_tick;
    u8 *data;
};

constinit static ChunkRecordMruEntry s_record_cache[CHUNK_RECORD_CACHE_SIZE]{};
constinit static u32 s_cache_head{};

constinit static SectorLruEntry s_sector_lru[SECTOR_LRU_CAPACITY]{};
constinit static u32 s_lru_clock{};
constinit static u8 s_sector_pool[SECTOR_LRU_CAPACITY * SECTOR_LRU_MAX_SLOT_SIZE]{};
constinit static int s_sector_pool_ready{};

constinit static NuMC3DS_Hook s_storage_hooks[6]{};

using RecordMapFindFn = void *(*)(void *map, const u32 *key_ptr);
using ValidateVersionFn = int (*)(u32 magic);
using StringReplaceFn = void *(*)(void *str, u32 off, u32 n0, const char *ptr, u32 ptr_len, u32 off2, u32 count);
using ReadFileFn = int (*)(void *stream, void *dst, u32 size);
using LockFn = void (*)(void *lock);
using UnlockFn = void (*)(void *lock);
using LookupFn = void (*)(u16 *meta, void *storage, const u32 *key);
using ReadSlotFn = u32 (*)(void *storage, u32 slot_idx, u32 offset, void *stream);
using ReleaseSlotFn = u32 (*)(void *storage, u32 slot_idx, void *stream);
using GetBufFn = void *(*)(void *stream);
using ValidateChunkFn = int (*)(void *record);
using SaveFn = int (*)(void *storage, void *record);

static void *chunk_storage_record_map_find_fast(void *map, const u32 *key_ptr) {
    if (!map || !key_ptr) {
        return nullptr;
    }
    u32 key = *key_ptr;

    for (int i = 0; i < CHUNK_RECORD_CACHE_SIZE; i++) {
        if (s_record_cache[i].map == map && s_record_cache[i].key == key) {
            return s_record_cache[i].val_ptr;
        }
    }

    void *result = reinterpret_cast<RecordMapFindFn>(s_storage_hooks[0].trampoline)(map, key_ptr);

    if (result) {
        u32 slot = s_cache_head++ & (CHUNK_RECORD_CACHE_SIZE - 1);
        s_record_cache[slot].map = map;
        s_record_cache[slot].key = key;
        s_record_cache[slot].val_ptr = result;
    }

    return result;
}

static int sector_lru_ensure_pool() {
    if (s_sector_pool_ready) {
        return 1;
    }
    for (u32 i = 0; i < SECTOR_LRU_CAPACITY; i++) {
        s_sector_lru[i].data = s_sector_pool + i * SECTOR_LRU_MAX_SLOT_SIZE;
        s_sector_lru[i].valid = 0;
    }
    s_sector_pool_ready = 1;
    return 1;
}

static SectorLruEntry *sector_lru_find(void *storage_ptr, u16 slot_file_index, u16 block_offset) {
    if (!s_sector_pool_ready) {
        return nullptr;
    }
    for (u32 i = 0; i < SECTOR_LRU_CAPACITY; i++) {
        if (s_sector_lru[i].valid && s_sector_lru[i].storage_ptr == storage_ptr &&
            s_sector_lru[i].slot_file_index == slot_file_index && s_sector_lru[i].block_offset == block_offset) {
            return &s_sector_lru[i];
        }
    }
    return nullptr;
}

static void sector_lru_insert(void *storage_ptr, u16 slot_file_index, u16 block_offset, u32 slot_size, const u8 *src) {
    if (slot_size > SECTOR_LRU_MAX_SLOT_SIZE || !src) {
        return;
    }
    if (!sector_lru_ensure_pool()) {
        return;
    }

    SectorLruEntry *entry = sector_lru_find(storage_ptr, slot_file_index, block_offset);
    if (!entry) {
        u32 oldest_idx = 0;
        u32 oldest_tick = 0xFFFFFFFFu;
        for (u32 i = 0; i < SECTOR_LRU_CAPACITY; i++) {
            if (!s_sector_lru[i].valid) {
                oldest_idx = i;
                break;
            }
            if (s_sector_lru[i].lru_tick < oldest_tick) {
                oldest_tick = s_sector_lru[i].lru_tick;
                oldest_idx = i;
            }
        }
        entry = &s_sector_lru[oldest_idx];
    }

    entry->valid = 1;
    entry->storage_ptr = storage_ptr;
    entry->slot_file_index = slot_file_index;
    entry->block_offset = block_offset;
    entry->slot_size = slot_size;
    entry->lru_tick = ++s_lru_clock;
    for (u32 j = 0; j < slot_size; j++) {
        entry->data[j] = src[j];
    }
}

static void sector_lru_invalidate(void *storage_ptr) {
    for (u32 i = 0; i < SECTOR_LRU_CAPACITY; i++) {
        if (s_sector_lru[i].storage_ptr == storage_ptr) {
            s_sector_lru[i].valid = 0;
        }
    }
}

static void numc3ds_clear_record_map_fast(void **result, void *map, void **first, void **last) {
    for (u32 i = 0; i < CHUNK_RECORD_CACHE_SIZE; i++) {
        if (s_record_cache[i].map == map) {
            s_record_cache[i].map = nullptr;
            s_record_cache[i].val_ptr = nullptr;
        }
    }
    reinterpret_cast<void (*)(void **, void *, void **, void **)>(s_storage_hooks[5].trampoline)(result, map, first,
                                                                                                 last);
}

static void *numc3ds_destroy_storage_fast(void *storage) {
    sector_lru_invalidate(storage);
    return (reinterpret_cast<void *(*)(void *)>(s_storage_hooks[4].trampoline))(storage);
}

static int numc3ds_decode_record_fast(void *this_ptr, void *stream, void *chunk_record, u32 slot_size, u32 is_cached,
                                      u32 buf_or_offset, u32 *out_status) {
    const u8 *sector_data;

    if (slot_size < FIXED_SLOT_RECORD_HEADER_SIZE) {
        return 0;
    }
    if (is_cached) {
        sector_data = fixed_slot_cached_buffer(this_ptr, buf_or_offset, slot_size, 0);
        if (!sector_data) {
            return 0;
        }
    } else {
        void *map = static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(this_ptr))->record_buffers);
        void **slot = static_cast<void **>(chunk_storage_record_map_find_fast(map, &slot_size));
        if (!slot) {
            slot = static_cast<void **>(
                (reinterpret_cast<RecordMapFindFn>(s_storage_hooks[0].trampoline))(map, &slot_size));
        }
        if (!slot) {
            return 0;
        }
        void *sl = *slot;
        if (!sl) {
            sl = reinterpret_cast<void *(*)(u32)>(SEAM_FixedSlotStorageDB_allocBuffer)(slot_size);
            if (!sl) {
                return 0;
            }
            *slot = sl;
        }

        ReadFileFn read_fn = reinterpret_cast<ReadFileFn>(SEAM_FileStream_read);
        if (!read_fn(stream, sl, slot_size)) {
            return 0;
        }
        sector_data = static_cast<const u8 *>(sl);
    }

    return fixed_slot_record_decode(this_ptr, chunk_record, sector_data, slot_size, out_status);
}

static int numc3ds_load_record_fast(void *this_ptr, void *chunk_record, u32 *out_status) {
    LockFn fn_lock = reinterpret_cast<LockFn>(SEAM_FixedSlotStorageDB_mutexLock);
    UnlockFn fn_unlock = reinterpret_cast<UnlockFn>(SEAM_FixedSlotStorageDB_mutexUnlock);
    LookupFn fn_lookup = reinterpret_cast<LookupFn>(SEAM_FixedSlotStorageDB_lookupMeta);
    ValidateChunkFn fn_val_chunk = reinterpret_cast<ValidateChunkFn>(SEAM_ChunkRecord_validate);

    void *lock = static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(this_ptr))->mutex);
    fn_lock(lock);

    s32 x = static_cast<FixedSlotRecordView *>(chunk_record)->coordinates[0];
    s32 z = static_cast<FixedSlotRecordView *>(chunk_record)->coordinates[1];
    u32 dim = *reinterpret_cast<u32 *>(static_cast<u8 *>(chunk_record) + CHUNK_RECORD_DIMENSION);
    u32 key = (dim << 28) | (((z + 8192) & 0x3FFF) << 14) | ((x + 8192) & 0x3FFF);

    u32 meta[6];
    fn_lookup(reinterpret_cast<u16 *>(meta), this_ptr, &key);
    s32 status = static_cast<s32>(meta[2]);
    if (status == -1) {
        fn_unlock(lock);
        return 0;
    }

    u16 slot_file_index = static_cast<u16>(meta[0]);
    u16 block_offset = static_cast<u16>(meta[0] >> 16);
    u16 num_sectors = static_cast<u16>(meta[1] >> 16);
    u32 slot_size, byte_offset;
    if (!fixed_slot_record_location(num_sectors, block_offset, &slot_size, &byte_offset)) {
        fn_unlock(lock);
        return 0;
    }

    u32 is_cached = 0;
    u32 buf_or_offset = 0;
    u8 stream_desc[64];

    u32 stock_cached_slot = *reinterpret_cast<u32 *>(static_cast<u8 *>(this_ptr) + DATABASE_CACHED_SLOT_ID);
    if (stock_cached_slot == slot_file_index) {
        is_cached = 1;
        buf_or_offset = byte_offset;
    } else {
        SectorLruEntry *hit = sector_lru_find(this_ptr, slot_file_index, block_offset);
        if (hit && hit->slot_size != slot_size) {
            hit->valid = 0;
            hit = nullptr;
        }
        if (hit) {
            hit->lru_tick = ++s_lru_clock;
            u32 local_status = 0;
            int dec_ok = fixed_slot_record_decode(this_ptr, chunk_record, hit->data, hit->slot_size, &local_status);
            if (dec_ok && fn_val_chunk(chunk_record)) {
                if (out_status) {
                    *out_status = local_status;
                }
                fn_unlock(lock);
                return 1;
            }
            fn_unlock(lock);
            return 0;
        }

        u32 *vtable = *static_cast<u32 **>(this_ptr);
        ReadSlotFn read_slot = reinterpret_cast<ReadSlotFn>(vtable[FIXED_SLOT_DB_VTBL_READ_SLOT]);
        if (!read_slot(this_ptr, slot_file_index, byte_offset + 20, stream_desc)) {
            fn_unlock(lock);
            return 0;
        }
        GetBufFn get_buf = reinterpret_cast<GetBufFn>(SEAM_FileStream_getBuffer);
        buf_or_offset = reinterpret_cast<u32>(get_buf(stream_desc));
    }

    u32 local_out_status = 0;
    int decode_ok = numc3ds_decode_record_fast(this_ptr, stream_desc, chunk_record, slot_size, is_cached, buf_or_offset,
                                               &local_out_status);

    if (!is_cached) {
        if (decode_ok && slot_size <= SECTOR_LRU_MAX_SLOT_SIZE) {
            void *map = static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(this_ptr))->record_buffers);
            void *found = chunk_storage_record_map_find_fast(map, &slot_size);
            if (found && *static_cast<const u8 **>(found)) {
                sector_lru_insert(this_ptr, slot_file_index, block_offset, slot_size, *static_cast<const u8 **>(found));
            }
        }

        u32 *vtable = *static_cast<u32 **>(this_ptr);
        ReleaseSlotFn rel_slot = reinterpret_cast<ReleaseSlotFn>(vtable[FIXED_SLOT_DB_VTBL_RELEASE_SLOT]);
        u32 rel_ok = rel_slot(this_ptr, slot_file_index, stream_desc);
        decode_ok = decode_ok && rel_ok;
    }

    if (!decode_ok) {
        fn_unlock(lock);
        return 0;
    }

    if (!fn_val_chunk(chunk_record)) {
        fn_unlock(lock);
        return 0;
    }

    if (out_status) {
        *out_status = local_out_status;
    }

    fn_unlock(lock);
    return 1;
}

static int numc3ds_save_record_fast(void *this_ptr, void *chunk_record) {
    int res = reinterpret_cast<SaveFn>(s_storage_hooks[3].trampoline)(this_ptr, chunk_record);
    /* saves run on the File IO worker while streaming workers read through the same cache */
    void *lock = static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(this_ptr))->mutex);
    reinterpret_cast<LockFn>(SEAM_FixedSlotStorageDB_mutexLock)(lock);
    sector_lru_invalidate(this_ptr);
    reinterpret_cast<UnlockFn>(SEAM_FixedSlotStorageDB_mutexUnlock)(lock);
    save_decision_record_result(res);
    return res;
}

int chunk_storage_fast_install_hooks() {
    s_storage_hooks[0].target = SEAM_ChunkStorageRecordMap_find;
    s_storage_hooks[0].replacement = reinterpret_cast<u32>(chunk_storage_record_map_find_fast);
    s_storage_hooks[0].expected[0] = 0xE92D4010u;
    s_storage_hooks[0].expected[1] = 0xE590C010u;

    s_storage_hooks[1].target = SEAM_FixedSlotStorageDB_decodeRecord;
    s_storage_hooks[1].replacement = reinterpret_cast<u32>(numc3ds_decode_record_fast);
    s_storage_hooks[1].expected[0] = 0xE92D4FF0u;
    s_storage_hooks[1].expected[1] = 0xE24DD07Cu;

    s_storage_hooks[2].target = SEAM_FixedSlotStorageDB_loadRecord;
    s_storage_hooks[2].replacement = reinterpret_cast<u32>(numc3ds_load_record_fast);
    s_storage_hooks[2].expected[0] = 0xE92D47F0u;
    s_storage_hooks[2].expected[1] = 0xE2804014u;

    s_storage_hooks[3].target = SEAM_FixedSlotStorageDB_saveRecord;
    s_storage_hooks[3].replacement = reinterpret_cast<u32>(numc3ds_save_record_fast);
    s_storage_hooks[3].expected[0] = 0xE92D4FF0u;
    s_storage_hooks[3].expected[1] = 0xE2805014u;

    s_storage_hooks[4].target = SEAM_FixedSlotStorageDB_baseDestructor;
    s_storage_hooks[4].replacement = reinterpret_cast<u32>(numc3ds_destroy_storage_fast);
    s_storage_hooks[4].expected[0] = 0xE92D4030u;
    s_storage_hooks[4].expected[1] = 0xE1A05000u;

    s_storage_hooks[5].target = SEAM_FixedSlotStorageDB_recordIndex_clear;
    s_storage_hooks[5].replacement = reinterpret_cast<u32>(numc3ds_clear_record_map_fast);
    s_storage_hooks[5].expected[0] = 0xE92D47F0u;
    s_storage_hooks[5].expected[1] = 0xE1A04001u;

    for (int i = 0; i < 6; i++) {
        if (s->host.install_hook(&s_storage_hooks[i])) {
            return -82 - i;
        }
    }
    return 0;
}
