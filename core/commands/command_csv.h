#ifndef NUMC3DS_COMMAND_CSV_H
#define NUMC3DS_COMMAND_CSV_H

#include "../native_string.h"

inline void command_append_csv(NativeGstdString &out, const NativeGstdString &value) {
    const char *bytes;
    u32 length;
    if (native_string_view(&out, &bytes, &length) && length) {
        NativeOwnedString separator(", ");
        native_string_append(&out, separator.get());
    }
    native_string_append(&out, &value);
}

#endif
