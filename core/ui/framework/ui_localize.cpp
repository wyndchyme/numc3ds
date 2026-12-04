#include "ui_localize.h"
#include "internal.h"

int ui_localized_string(const char *key, const char *fallback, u32 *out_handle) {
    u32 source = 0;
    u32 result = 0;
    u32 scratch = 0;
    const char *text = nullptr;
    if (!out_handle) {
        return 0;
    }
    *out_handle = 0;
    if (key && key[0]) {
        (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&source, key, &scratch);
        (reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get))(&result, &source, nullptr);
        if (result) {
            cp(&text, &result, sizeof(text));
        }
        if (text && text[0] && !streq(text, key)) {
            (reinterpret_cast<StrCtor>(SEAM_StrCtor))(out_handle, text, &scratch);
        }
        if (result) {
            (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&result);
        }
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&source);
    }
    if (!*out_handle) {
        text = fallback;
        if (!text) {
            text = key ? key : "";
        }
        (reinterpret_cast<StrCtor>(SEAM_StrCtor))(out_handle, text, &scratch);
    }
    return *out_handle != 0;
}
void ui_localized_label(char *out, unsigned cap, const char *key, const char *fallback) {
    u32 handle = 0;
    const char *text = nullptr;
    if (!out || !cap) {
        return;
    }
    out[0] = 0;
    if (ui_localized_string(key, fallback, &handle)) {
        cp(&text, &handle, sizeof(text));
        copy_text(out, text ? text : "", cap - 1);
        (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&handle);
    }
}

void ui_localized_format(char *out, unsigned cap, const char *key, const char *fallback, const char *const *arguments,
                         unsigned count) {
    char format[256];
    unsigned length = 0;
    unsigned next_argument = 0;
    if (!out || !cap) {
        return;
    }
    out[0] = 0;
    ui_localized_label(format, sizeof(format), key, fallback);
    for (unsigned i = 0; format[i] && length + 1 < cap;) {
        if (format[i] == '%' && format[i + 1] == '%') {
            out[length++] = '%';
            i += 2;
            continue;
        }
        unsigned argument = next_argument;
        unsigned end = i + 1;
        if (format[i] == '%') {
            if (format[end] >= '1' && format[end] <= '9' && format[end + 1] == '$') {
                argument = static_cast<unsigned>(format[end] - '1');
                end += 2;
            }
            if (format[end] == 's' && argument < count && arguments && arguments[argument]) {
                append(out, cap, &length, arguments[argument]);
                next_argument++;
                i = end + 1;
                continue;
            }
        }
        out[length++] = format[i++];
        out[length] = 0;
    }
    out[length] = 0;
}
