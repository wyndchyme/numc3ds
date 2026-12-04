#include "world/storage/storage_views.h"
#include "fixed_slot_buffer.h"
#include "fixed_slot_record.h"

int fixed_slot_record_location(u32 sectors, u32 block, u32 *size, u32 *offset) {
    if (!sectors || sectors > (static_cast<u32>(-1) >> 10)) {
        return 0;
    }
    u32 bytes = sectors << 10;
    if (bytes < FIXED_SLOT_RECORD_HEADER_SIZE || block > (static_cast<u32>(-1) - 20 - bytes) / bytes) {
        return 0;
    }
    *size = bytes;
    *offset = block * bytes;
    return 1;
}

u8 *fixed_slot_cached_buffer(void *database, u32 offset, u32 size, int writing) {
    u8 *base = static_cast<u8 *>(database);
    /* RotateActiveFixedSlotFileForSmallRecords (0x007D758C) sets these fields */
    u8 *buffer = reinterpret_cast<FixedSlotDatabaseView *>(base)->cached_buffer;
    u32 capacity = reinterpret_cast<FixedSlotDatabaseView *>(base)->cached_capacity;
    u32 written = reinterpret_cast<FixedSlotDatabaseView *>(base)->cached_written;
    u32 available = writing ? capacity : written;
    if (!buffer || written > capacity || offset > available || size > available - offset) {
        return nullptr;
    }
    return buffer + offset;
}
