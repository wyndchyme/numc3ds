#include "../command_item_name.h"
#include "../native_types.h"
#include "../../internal.h"

int command_item_display_name(const void *item_instance, char *out, unsigned capacity) {
    NativeGstdString name = {};
    int success = 0;
    if (!item_instance || !out || !capacity) {
        return 0;
    }
    out[0] = 0;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_getDisplayName)(&name, item_instance);
    const char *bytes;
    u32 length;
    if (native_string_view(&name, &bytes, &length) && length < capacity) {
        cp(out, bytes, length);
        out[length] = 0;
        success = 1;
    }
    if (name.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&name);
    }
    return success;
}
