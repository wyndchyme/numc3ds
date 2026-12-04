#include "world/storage/storage_views.h"
#include <cstddef>
#include "fixed_slot_record.h"
#include "chunk_storage_index.h"

int fixed_slot_record_decode(void *database, void *record, const u8 *data, u32 size, u32 *status) {
    if (!record || !fixed_slot_record_validate(data, size)) {
        return 0;
    }
    u32 magic = fixed_slot_read_word(data + offsetof(FixedSlotHeader, magic));
    int version = reinterpret_cast<int (*)(u32)>(SEAM_FixedSlotStorageDB_validateVersion)(magic);
    if (version != 0 && version != 1) {
        return 0;
    }
    const s32 *coordinates = static_cast<const s32 *>(record);
    ChunkStorageKey key;
    if (!chunk_storage_key(coordinates[1], coordinates[2], static_cast<u32>(coordinates[3]), &key)) {
        return 0;
    }
    ChunkStorageIndex *index = static_cast<ChunkStorageIndex *>(static_cast<FixedSlotDatabaseView *>(database)->index);
    u32 low = fixed_slot_read_word(data + offsetof(FixedSlotHeader, key_low));
    u32 high = magic == FIXED_SLOT_RECORD_WIDE_MAGIC
                   ? fixed_slot_read_word(data + offsetof(FixedSlotWideHeader, key_high))
                   : 0;
    if (!index || low != key.low || high != index->active_key_high) {
        return 0;
    }
    const u8 *descriptors = data + fixed_slot_record_descriptor_start(data);
    *static_cast<u8 *>(record) = descriptors[0];
    using ReplaceFn = void *(*)(void *, u32, u32, const char *, u32, u32, u32);
    ReplaceFn replace = reinterpret_cast<ReplaceFn>(SEAM_StdString_replaceCstrRange);
    for (u32 i = 0; i < FIXED_SLOT_RECORD_FIELDS; i++) {
        FixedSlotField field = fixed_slot_read_field(descriptors, i);
        void *compressed = &static_cast<FixedSlotRecordView *>(record)->compressed[i];
        void *raw = &static_cast<FixedSlotRecordView *>(record)->raw[i];
        replace(raw, 0, static_cast<u32>(-1), "", 0, 0, 0);
        replace(compressed, 0, static_cast<u32>(-1), "", 0, 0, 0);
        static_cast<FixedSlotRecordView *>(record)->sizes[i] = 0;
        if (field.length) {
            replace(compressed, 0, 0, reinterpret_cast<const char *>(data) + field.offset, field.length, 0,
                    field.length);
            static_cast<FixedSlotRecordView *>(record)->sizes[i] = field.decoded_length;
        }
    }
    if (status) {
        *status = static_cast<u32>(version);
    }
    return 1;
}
