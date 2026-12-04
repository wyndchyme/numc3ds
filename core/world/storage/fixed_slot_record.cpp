#include "fixed_slot_record.h"
#include <cstddef>
#include "chunk_record_format.h"

u32 fixed_slot_record_header_size(const u8 *data) {
    return fixed_slot_read_word(data) == FIXED_SLOT_RECORD_WIDE_MAGIC ? FIXED_SLOT_RECORD_WIDE_HEADER_SIZE
                                                                      : FIXED_SLOT_RECORD_HEADER_SIZE;
}

u32 fixed_slot_record_descriptor_start(const u8 *data) {
    if (fixed_slot_read_word(data) == FIXED_SLOT_RECORD_WIDE_MAGIC) {
        return offsetof(FixedSlotWideHeader, descriptors);
    }
    return offsetof(FixedSlotHeader, descriptors);
}

int fixed_slot_record_validate(const u8 *data, u32 size) {
    if (!data || size < FIXED_SLOT_RECORD_HEADER_SIZE) {
        return 0;
    }
    u32 header_size = fixed_slot_record_header_size(data);
    if (size < header_size) {
        return 0;
    }
    u32 descriptor_start = fixed_slot_record_descriptor_start(data);
    u32 version = data[descriptor_start] | static_cast<u32>(data[descriptor_start + 1]) << 8;
    if (version > CHUNK_RECORD_FULL_HEIGHT) {
        return 0;
    }
    for (u32 i = 0; i < FIXED_SLOT_RECORD_FIELDS; i++) {
        FixedSlotField field = fixed_slot_read_field(data + descriptor_start, i);
        if (field.length && (field.offset < header_size || field.offset > size || field.length > size - field.offset ||
                             field.decoded_length > 0xFFFFFFF1u)) {
            return 0;
        }
    }
    return 1;
}
