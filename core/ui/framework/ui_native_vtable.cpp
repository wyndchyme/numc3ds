#include "ui_heap.h"
#include "ui_native_vtable.h"

#include "state.h"
#include "ui_seam_bridge.h"

int ui_native_vtable_clone(UiNativeVtable *clone, const void *source_entries, u32 entry_bytes, u32 prefix_bytes) {
    if (!clone || clone->allocation || !source_entries || !entry_bytes) {
        return 0;
    }
    if (prefix_bytes > 0xffffffffu - entry_bytes) {
        return 0;
    }

    u32 allocation_bytes = prefix_bytes + entry_bytes;
    void *allocation = ui_heap_alloc(allocation_bytes);
    if (!allocation) {
        return 0;
    }

    cp(allocation, static_cast<const u8 *>(source_entries) - prefix_bytes, allocation_bytes);
    clone->allocation = allocation;
    clone->entries = static_cast<u8 *>(allocation) + prefix_bytes;
    clone->source_entries = source_entries;
    clone->entry_bytes = entry_bytes;
    clone->prefix_bytes = prefix_bytes;
    return 1;
}

void ui_native_vtable_destroy(UiNativeVtable *clone) {
    if (!clone) {
        return;
    }
    if (clone->allocation && s && s->host.heap_free) {
        ui_heap_free(clone->allocation);
    }
    zero(clone, sizeof(*clone));
}

int ui_native_vtable_patch(UiNativeVtable *clone, u32 slot, void *replacement, void **original) {
    if (!clone || !clone->entries || !replacement || slot >= clone->entry_bytes / sizeof(void *)) {
        return 0;
    }

    void **entries;
    entries = static_cast<void **>(clone->entries);
    if (original) {
        *original = entries[slot];
    }
    entries[slot] = replacement;
    return 1;
}

void ui_native_vtable_apply(void *object, u32 vtable_offset, const UiNativeVtable *clone) {
    if (!object || !clone || !clone->entries) {
        return;
    }
    *reinterpret_cast<void **>(static_cast<u8 *>(object) + vtable_offset) = clone->entries;
}
