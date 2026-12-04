#include "current_language.h"
#include "../commands/native_types.h"
#include "../seams.h"
#include "../state.h"

int current_language_code(char *output, u32 capacity) {
    NativeGstdString selected = {};
    int valid = 0;
    if (!output || !capacity) {
        return 0;
    }
    output[0] = 0;
    void *locale = reinterpret_cast<void *(*)()>(SEAM_GetActiveLocaleResourcePointer)();
    if (!locale) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_CopyLocaleSharedStringFromRecord)(&selected, locale);
    const char *bytes;
    u32 length;
    if (native_string_view(&selected, &bytes, &length) && length && length < capacity) {
        cp(output, bytes, length);
        output[length] = 0;
        valid = 1;
    }
    if (selected.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&selected);
    }
    return valid;
}
