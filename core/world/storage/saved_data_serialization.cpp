#include "saved_data_serialization.h"
#include "../../hook_manager.h"
#include "../../native_string.h"
#include "../../runtime/game_heap.h"
#include "../../util/console_model.h"

namespace {
constexpr unsigned write_bytes_slot = 0x28 / sizeof(u32);
constexpr unsigned output_slots = write_bytes_slot + 1;

struct StringHeader {
    s32 references;
    u32 capacity;
    u32 length;
};
static_assert(sizeof(StringHeader) == 12);

struct StringOutput {
    const u32 *vtable;
    NativeGstdString *target;
};
static_assert(offsetof(StringOutput, target) == 4);

struct MeasuredOutput {
    const u32 *vtable;
    u8 *bytes;
    u32 capacity;
    u32 size;
    bool overflow;
};

void write_bytes(MeasuredOutput *output, const void *bytes, u32 length) {
    if (output->overflow || length > output->capacity - output->size) {
        output->overflow = true;
        return;
    }
    if (output->bytes && length) {
        cp(output->bytes + output->size, bytes, length);
    }
    output->size += length;
}

void serialize_saved_data(const NativeGstdString *name, void *tag, StringOutput *output) {
    using Serialize = void (*)(const NativeGstdString *, void *, void *);
    const auto serialize = reinterpret_cast<Serialize>(SEAM_WriteCompoundTagEntryPayload);
    if (!console_is_old3ds() || output->vtable != reinterpret_cast<const u32 *>(SEAM_StringByteOutput_vtable)) {
        serialize(name, tag, output);
        return;
    }

    // the stock primitive writers send their bytes through this slot, including strings and arrays
    u32 vtable[output_slots];
    cp(vtable, output->vtable, sizeof(vtable));
    vtable[write_bytes_slot] = reinterpret_cast<u32>(write_bytes);
    const u32 allocation_overhead = sizeof(StringHeader) + 2;
    MeasuredOutput measure{vtable, nullptr, UINT32_MAX - allocation_overhead, 0, false};
    serialize(name, tag, &measure);
    if (!measure.size || measure.overflow) {
        serialize(name, tag, output);
        return;
    }

    auto *header =
        static_cast<StringHeader *>(game_heap_try_allocate_default(measure.size + allocation_overhead, 4, 0));
    if (!header) {
        serialize(name, tag, output);
        return;
    }
    auto *bytes = reinterpret_cast<u8 *>(header + 1);
    MeasuredOutput writer{vtable, bytes, measure.size, 0, false};
    serialize(name, tag, &writer);
    if (writer.overflow || writer.size != measure.size) {
        reinterpret_cast<void (*)(void *)>(SEAM_GameHeap_freeIfNonNull)(header);
        serialize(name, tag, output);
        return;
    }

    // publish a native string only after the whole record is written
    *header = {0, writer.size, writer.size};
    bytes[writer.size] = 0;
    native_string_release(output->target);
    output->target->handle = reinterpret_cast<u32>(bytes);
}
}  // namespace

int saved_data_serialization_install() {
    return hook_manager_patch_call(SEAM_Level_serializeSavedDataCall, 0xEBFC9CDDu,
                                   reinterpret_cast<u32>(serialize_saved_data));
}
