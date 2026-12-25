#include "value_read_fast.h"
#include "../../hook_manager.h"
#include "../../rt.h"
#include "../../seams.h"

/* A stored value sits at the front of a slot of a fixed size, for a map 66 KB in a slot of 128. The game reads the
   whole slot. Read the start, which holds the lengths, and then only as far as the value goes. */
namespace {
enum { FIRST_READ = 4096 };

struct ValueHeader {
    u32 magic;
    u32 name_length;
    u32 key_high;
    u32 generation;
};
static_assert(sizeof(ValueHeader) == 0x10);

using ReadStream = int (*)(void *, void *, u32);

u32 bytes_used(const u8 *slot, u32 slot_size) {
    ValueHeader header;
    cp(&header, slot, sizeof(header));
    u32 value_length;
    if (!reinterpret_cast<int (*)(u32)>(SEAM_FixedSlotStorageDB_validateMagic)(header.magic) ||
        header.name_length > FIRST_READ - sizeof(header) - sizeof(value_length)) {
        return slot_size;
    }
    const u32 value_start = sizeof(header) + header.name_length + sizeof(value_length);
    cp(&value_length, slot + value_start - sizeof(value_length), sizeof(value_length));
    return value_length > slot_size - value_start ? slot_size : value_start + value_length;
}

int read_value(void *stream, u8 *slot, u32 slot_size) {
    const auto read = reinterpret_cast<ReadStream>(SEAM_FileStream_read);
    if (slot_size <= FIRST_READ * 2) {
        return read(stream, slot, slot_size);
    }
    if (!read(stream, slot, FIRST_READ)) {
        return 0;
    }
    const u32 used = bytes_used(slot, slot_size);
    return used <= FIRST_READ || read(stream, slot + FIRST_READ, used - FIRST_READ);
}
}  // namespace

int value_read_fast_install() {
    return hook_manager_patch_call(SEAM_FixedSlotValueDatabase_readSlotCall, 0xEBFED6BFu,
                                   reinterpret_cast<u32>(read_value));
}
