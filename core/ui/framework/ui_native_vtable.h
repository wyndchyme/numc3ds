#ifndef NUMC3DS_UI_NATIVE_VTABLE_H
#define NUMC3DS_UI_NATIVE_VTABLE_H

#include "rt.h"

/* a copy of a native C++ vtable, including its ABI metadata prefix, table and prefix sizes must match 1.9.19 */
struct UiNativeVtable {
    void *allocation;
    void *entries;
    const void *source_entries;
    u32 entry_bytes;
    u32 prefix_bytes;
};

/* clone must be zero-initialized or destroyed before reuse, returns 1 on success */
int ui_native_vtable_clone(UiNativeVtable *clone, const void *source_entries, u32 entry_bytes, u32 prefix_bytes);
/* Destroy borrowing objects or restore their original vtables before freeing the clone */
void ui_native_vtable_destroy(UiNativeVtable *clone);

int ui_native_vtable_patch(UiNativeVtable *clone, u32 slot, void *replacement, void **original);
/* object borrows clone->entries, keep the clone alive until the object is
   destroyed or assigned another vtable */
void ui_native_vtable_apply(void *object, u32 vtable_offset, const UiNativeVtable *clone);

#endif
