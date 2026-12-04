#include "world/storage/storage_views.h"
#include "world/world_views.h"
#include "game_views.h"
#include "chunk_storage.h"
#include "chunk_storage_index.h"
#include "chunk_save_completion.h"
#include "fixed_slot_record.h"
#include "fixed_slot_value.h"
#include "fixed_slot_buffer.h"
#include "level_metadata.h"
#include "level_storage_version.h"
#include "../../hook_manager.h"
#include "../chunk/level_chunk_storage.h"

enum {
    LEVEL_STORAGE_CORRUPT = 0x14,
    CHUNK_RECORD_COMPRESSED_FIELDS = 0x40,
    CHUNK_RECORD_RAW_SIZES = 0x10,
};

enum {
    FIXED_SLOT_DB_VTBL_LOAD_INDEX = 27,
    FIXED_SLOT_DB_VTBL_RECONCILE_FILE_IDS = 12,
    FIXED_SLOT_DB_VTBL_REMOVE_STALE_FILES = 13,
    FIXED_SLOT_DB_VTBL_FLUSH_RECORD_SLOTS = 14,
};

constinit static NuMC3DS_Hook read_hook{}, write_hook{}, record_hook{}, recover_hook{}, magic_hook{}, version_hook{},
    init_hook{};
constinit static NuMC3DS_Hook serialize_hook{};

static ChunkStorageIndex *database_index(void *database) {
    return static_cast<ChunkStorageIndex *>(static_cast<FixedSlotDatabaseView *>(database)->index);
}

static void lock_database(void *database) {
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexLock)(
        static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(database))->mutex));
}

static void unlock_database(void *database) {
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexUnlock)(
        static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(database))->mutex));
}

static void fail_database(void *database) {
    void *owner = static_cast<FixedSlotDatabaseView *>(database)->storage;
    if (owner) {
        *(static_cast<u8 *>(owner) + LEVEL_STORAGE_CORRUPT) = 1;
    }
}

static int record_location_valid(ChunkStorageIndex *index, ChunkStorageKey key) {
    ChunkSlotMetadata metadata;
    u32 size, offset;
    return !chunk_storage_index_find(index, key, &metadata) || metadata.words[2] == static_cast<u32>(-1) ||
           fixed_slot_record_location(metadata.words[1] >> 16, metadata.words[0] >> 16, &size, &offset);
}

int chunk_storage_record_exists(void *database, const void *record) {
    const s32 *fields = static_cast<const s32 *>(record);
    ChunkStorageKey key;
    if (!chunk_storage_key(fields[1], fields[2], static_cast<u32>(fields[3]), &key)) {
        fail_database(database);
        return 1;
    }
    ChunkSlotMetadata metadata;
    return chunk_storage_index_find(database_index(database), key, &metadata);
}

static int read_record(void *database, s32 *record, u32 *status) {
    lock_database(database);
    ChunkStorageIndex *index = database_index(database);
    ChunkStorageKey key;
    if (!index || index->failed || !chunk_storage_key(record[1], record[2], static_cast<u32>(record[3]), &key) ||
        !record_location_valid(index, key)) {
        fail_database(database);
        unlock_database(database);
        return 0;
    }
    u32 previous_high = index->active_key_high;
    s32 x = record[1];
    s32 z = record[2];
    index->active_key_high = key.high;
    record[1] = static_cast<s32>(key.low & 0x3FFFu) - 8192;
    record[2] = static_cast<s32>((key.low >> 14) & 0x3FFFu) - 8192;
    int result = reinterpret_cast<int (*)(void *, void *, u32 *)>(read_hook.trampoline)(database, record, status);
    record[1] = x;
    record[2] = z;
    index->active_key_high = previous_high;
    unlock_database(database);
    return result;
}

static int write_record(void *database, s32 *record) {
    lock_database(database);
    ChunkStorageIndex *index = database_index(database);
    ChunkStorageKey key;
    if (!index || index->failed || !chunk_storage_key(record[1], record[2], static_cast<u32>(record[3]), &key) ||
        !record_location_valid(index, key)) {
        fail_database(database);
        unlock_database(database);
        return 0;
    }
    u32 previous_high = index->active_key_high;
    s32 x = record[1];
    s32 z = record[2];
    index->active_key_high = key.high;
    record[1] = static_cast<s32>(key.low & 0x3FFFu) - 8192;
    record[2] = static_cast<s32>((key.low >> 14) & 0x3FFFu) - 8192;
    int result = reinterpret_cast<int (*)(void *, void *)>(write_hook.trampoline)(database, record);
    record[1] = x;
    record[2] = z;
    index->active_key_high = previous_high;
    if (index->failed || !result) {
        fail_database(database);
        result = 0;
    }
    unlock_database(database);
    return result;
}

static int write_slot(void *database, void *stream, u32 slot_size, const u8 *record, u32, u32 generation, int cached,
                      u32 offset) {
    u8 *buffer;
    if (cached) {
        buffer = fixed_slot_cached_buffer(database, offset, slot_size, 1);
        if (!buffer) {
            return 0;
        }
    } else {
        void **entry = reinterpret_cast<void **(*)(void *, const u32 *)>(SEAM_ChunkStorageRecordMap_find)(
            static_cast<u8 *>((static_cast<FixedSlotDatabaseView *>(database))->record_buffers), &slot_size);
        if (!entry) {
            return 0;
        }
        if (!*entry) {
            *entry = reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector)(
                slot_size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
        }
        buffer = static_cast<u8 *>(*entry);
        if (!buffer) {
            return 0;
        }
    }
    if (slot_size < FIXED_SLOT_RECORD_WIDE_HEADER_SIZE) {
        return 0;
    }
    for (u32 i = 0; i < FIXED_SLOT_RECORD_WIDE_HEADER_SIZE; i++) {
        buffer[i] = 0;
    }
    FixedSlotWideHeader *header = reinterpret_cast<FixedSlotWideHeader *>(buffer);
    const s32 *coordinates = reinterpret_cast<const s32 *>(record);
    ChunkStorageKey key;
    if (!chunk_storage_key(coordinates[1], coordinates[2], static_cast<u32>(coordinates[3]), &key)) {
        return 0;
    }
    header->magic = FIXED_SLOT_RECORD_WIDE_MAGIC;
    header->key_low = key.low;
    header->key_high = database_index(database)->active_key_high;
    header->generation = generation;
    header->descriptors.version = record[0];
    u32 used = FIXED_SLOT_RECORD_WIDE_HEADER_SIZE;
    for (u32 i = 0; i < FIXED_SLOT_RECORD_FIELDS; i++) {
        FixedSlotField *field = &header->descriptors.fields[i];
        field->index = static_cast<u32>(-1);
        const u8 *compressed =
            reinterpret_cast<const u8 *>((reinterpret_cast<const FixedSlotRecordView *>(record))->compressed[i].handle);
        u32 length = reinterpret_cast<const u32 *>(compressed)[-1];
        if (!length) {
            continue;
        }
        if (length > slot_size - used) {
            return 0;
        }
        field->index = i;
        field->offset = used;
        field->length = length;
        field->decoded_length = reinterpret_cast<const FixedSlotRecordView *>(record)->sizes[i];
        for (u32 j = 0; j < length; j++) {
            buffer[used + j] = compressed[j];
        }
        used += length;
    }
    if (cached) {
        u32 *written = &static_cast<FixedSlotDatabaseView *>(database)->cached_written;
        if (*written < offset + slot_size) {
            *written = offset + slot_size;
        }
        return 1;
    }
    for (unsigned attempt = 0; attempt < 3; attempt++) {
        u32 position = reinterpret_cast<u32 (*)(void *)>(SEAM_FileStream_getBuffer)(stream);
        if (position != offset && !reinterpret_cast<int (*)(void *, u32)>(SEAM_FileStream_seek)(stream, offset)) {
            return 0;
        }
        if (reinterpret_cast<int (*)(void *, const void *, u32)>(SEAM_FileStream_write)(stream, buffer, slot_size)) {
            return 1;
        }
    }
    return 0;
}

static int recover_record(void *database, void *stream, u16 slot, u32 slot_size, u16 file_id, int copied, u32 scale) {
    u32 header[4];
    if ((slot_size & 1023u) || (scale & 3u) || slot_size / 1024 > 65535 || scale / 4 > 255 ||
        !reinterpret_cast<int (*)(void *, void *, u32)>(SEAM_FileStream_read)(stream, header, sizeof(header))) {
        return 0;
    }
    ChunkStorageKey key = {header[1], 0};
    u32 generation;
    if (header[0] == FIXED_SLOT_RECORD_WIDE_MAGIC) {
        key.high = header[2];
        generation = header[3];
    } else {
        if (!reinterpret_cast<int (*)(u32)>(magic_hook.trampoline)(header[0])) {
            return 0;
        }
        generation = header[2];
    }
    ChunkStorageIndex *index = database_index(database);
    ChunkSlotMetadata previous;
    if (chunk_storage_index_find(index, key, &previous) && copied && (previous.words[2] & 0x80000000u) &&
        (generation & 0x7FFFFFFFu) < (previous.words[2] & 0x7FFFFFFFu)) {
        return 1;
    }
    ChunkSlotMetadata metadata = {{file_id | static_cast<u32>(slot) << 16,
                                   0xFFu | ((scale / 4) << 8) | ((slot_size / 1024) << 16),
                                   (generation & 0x7FFFFFFFu) | (copied ? 0x80000000u : 0)}};
    chunk_storage_index_assign(index, key, &metadata);
    if (index->failed) {
        fail_database(database);
        return 0;
    }
    return 1;
}

static int valid_magic(u32 magic) {
    return magic == FIXED_SLOT_RECORD_WIDE_MAGIC || reinterpret_cast<int (*)(u32)>(magic_hook.trampoline)(magic);
}

static int record_version(u32 magic) {
    return magic == FIXED_SLOT_RECORD_WIDE_MAGIC ? 1 : reinterpret_cast<int (*)(u32)>(version_hook.trampoline)(magic);
}

static void initialize_database(void *database) {
    if (*static_cast<u32 *>(database) != SEAM_FixedSlotChunkDatabase_vtable) {
        reinterpret_cast<ThisFn>(init_hook.trampoline)(database);
        return;
    }
    lock_database(database);
    u32 *vtable = *static_cast<u32 **>(database);
    int loaded = reinterpret_cast<int (*)(void *)>(vtable[FIXED_SLOT_DB_VTBL_LOAD_INDEX])(database);
    ChunkStorageIndex *index = database_index(database);
    if (!index || !index->records || !index->dirty_files) {
        fail_database(database);
    } else {
        if (!loaded) {
            reinterpret_cast<ThisFn>(vtable[FIXED_SLOT_DB_VTBL_RECONCILE_FILE_IDS])(database);
        }
        if (index->failed) {
            fail_database(database);
        } else {
            reinterpret_cast<ThisFn>(vtable[FIXED_SLOT_DB_VTBL_REMOVE_STALE_FILES])(database);
            reinterpret_cast<ThisFn>(vtable[FIXED_SLOT_DB_VTBL_FLUSH_RECORD_SLOTS])(database);
        }
    }
    unlock_database(database);
}

static void serialize_chunk(void *chunk, void *record) {
    void *dimension = static_cast<LevelChunkView *>(chunk)->dimension;
    void *level = dimension ? static_cast<DimensionView *>(dimension)->level : nullptr;
    void *storage = level ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_getLevelStorage)(level) : nullptr;
    if (!storage || static_cast<LevelStorageView *>(storage)->corrupt) {
        return;
    }
    void *data = reinterpret_cast<u8 *>(&static_cast<LevelView *>(level)->data);
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexLock)(reinterpret_cast<void *>(SEAM_LevelMetadata_lock));
    int ready =
        static_cast<LevelDataView *>(data)->file_version == LEVEL_STORAGE_SUPPORTED_VERSION ||
        level_metadata_commit(reinterpret_cast<u8 *>(&static_cast<LevelStorageView *>(storage)->directory), data);
    reinterpret_cast<ThisFn>(SEAM_FixedSlotStorageDB_mutexUnlock)(reinterpret_cast<void *>(SEAM_LevelMetadata_lock));
    if (!ready) {
        static_cast<LevelStorageView *>(storage)->corrupt = 1;
        return;
    }
    level_chunk_begin_save(chunk);
    reinterpret_cast<void (*)(void *, void *)>(serialize_hook.trampoline)(chunk, record);
}

int chunk_storage_install_hooks() {
    int result = chunk_storage_index_install();
    if (!result) {
        result = fixed_slot_value_install();
    }
    if (!result) {
        result = hook_install_layer_pair(&read_hook, SEAM_FixedSlotStorageDB_loadRecord, read_record, 0xE92D47F0u,
                                         0xE2804014u);
    }
    if (!result) {
        result = hook_install_layer_pair(&write_hook, SEAM_FixedSlotStorageDB_saveRecord, write_record, 0xE92D4FF0u,
                                         0xE2805014u);
    }
    if (!result) {
        result = hook_install_pair(&record_hook, SEAM_FixedSlotChunkDatabase_writeRecord, write_slot, 0xE92D4FFFu,
                                   0xE1A06000u);
    }
    if (!result) {
        result = hook_install_pair(&recover_hook, SEAM_FixedSlotChunkDatabase_indexRecord, recover_record, 0xE92D4FF0u,
                                   0xE24DD03Cu);
    }
    if (!result) {
        result = hook_install_pair(&magic_hook, SEAM_FixedSlotStorageDB_validateMagic, valid_magic, 0xE59F2020u,
                                   0xE3A01002u);
    }
    if (!result) {
        result = hook_install_pair(&version_hook, SEAM_FixedSlotStorageDB_validateVersion, record_version, 0xE59F201Cu,
                                   0xE1A01000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&init_hook, SEAM_FixedSlotDatabase_synchronizeAndFlush, initialize_database,
                                         0xE92D4070u, 0xE1A05000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&serialize_hook, SEAM_LevelChunk_serializeStorageRecord, serialize_chunk,
                                         0xE92D40F0u, 0xE24DD014u);
    }
    if (!result) {
        result = chunk_save_completion_install();
    }
    return result;
}
