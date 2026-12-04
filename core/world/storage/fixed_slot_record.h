#ifndef NUMC3DS_FIXED_SLOT_RECORD_H
#define NUMC3DS_FIXED_SLOT_RECORD_H
#include <stddef.h>
#include <3ds/types.h>

enum { FIXED_SLOT_RECORD_FIELDS = 6, FIXED_SLOT_RECORD_WIDE_MAGIC = 0x36424443u };

struct FixedSlotField {
    u32 index;
    u32 offset;
    u32 length;
    u32 decoded_length;
};

struct FixedSlotDescriptors {
    u32 version;
    FixedSlotField fields[FIXED_SLOT_RECORD_FIELDS];
};

struct FixedSlotHeader {
    u32 magic;
    u32 key_low;
    u32 generation;
    FixedSlotDescriptors descriptors;
};

struct FixedSlotWideHeader {
    u32 magic;
    u32 key_low;
    u32 key_high;
    u32 generation;
    FixedSlotDescriptors descriptors;
    u32 reserved;
};

enum {
    FIXED_SLOT_RECORD_HEADER_SIZE = sizeof(FixedSlotHeader),
    FIXED_SLOT_RECORD_WIDE_HEADER_SIZE = sizeof(FixedSlotWideHeader)
};

static_assert(sizeof(FixedSlotField) == 16, "Fixed-slot field size");
static_assert(sizeof(FixedSlotHeader) == 112, "Fixed-slot header size");
static_assert(sizeof(FixedSlotWideHeader) == 120, "Wide fixed-slot header size");
static_assert(offsetof(FixedSlotHeader, descriptors) == 12, "Fixed-slot descriptors");
static_assert(offsetof(FixedSlotWideHeader, descriptors) == 16, "Wide fixed-slot descriptors");

static inline u32 fixed_slot_read_word(const u8 *data) {
    return data[0] | static_cast<u32>(data[1]) << 8 | static_cast<u32>(data[2]) << 16 | static_cast<u32>(data[3]) << 24;
}

static inline FixedSlotField fixed_slot_read_field(const u8 *descriptors, u32 index) {
    const u8 *bytes = descriptors + offsetof(FixedSlotDescriptors, fields) + index * sizeof(FixedSlotField);
    FixedSlotField field;
    field.index = fixed_slot_read_word(bytes + offsetof(FixedSlotField, index));
    field.offset = fixed_slot_read_word(bytes + offsetof(FixedSlotField, offset));
    field.length = fixed_slot_read_word(bytes + offsetof(FixedSlotField, length));
    field.decoded_length = fixed_slot_read_word(bytes + offsetof(FixedSlotField, decoded_length));
    return field;
}

u32 fixed_slot_record_header_size(const u8 *data);
u32 fixed_slot_record_descriptor_start(const u8 *data);

int fixed_slot_record_validate(const u8 *data, u32 size);
int fixed_slot_record_decode(void *database, void *record, const u8 *data, u32 size, u32 *status);

#endif
