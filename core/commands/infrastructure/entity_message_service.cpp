#include "../entity_message_service.h"
#include "../native_types.h"
#include "../../internal.h"

enum {
    ENTITY_VTBL_SEND_MESSAGE = 331,
};

int command_entity_display_localizable(void *entity, const char *key, const char *const *arguments, unsigned count) {
    NativeGstdString source = {};
    NativeGstdString values[16] = {};
    NativeVector parameters;
    u32 scratch = 0;
    int success = 0;
    if (!entity || !key || count > 16 || (count && !arguments)) {
        return 0;
    }
    void **vtable;
    vtable = *static_cast<void ***>(entity);
    if (!vtable || !vtable[ENTITY_VTBL_SEND_MESSAGE]) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&source, key, &scratch);
    if (!source.handle) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&values[index], arguments[index] ? arguments[index] : "", &scratch);
        if (!values[index].handle) {
            goto cleanup;
        }
    }
    parameters.begin = reinterpret_cast<u32>(values);
    parameters.end = reinterpret_cast<u32>(values + count);
    parameters.capacity = parameters.end;
    reinterpret_cast<void (*)(void *, void *, void *, int)>(vtable[ENTITY_VTBL_SEND_MESSAGE])(entity, &source,
                                                                                              &parameters, 0);
    success = 1;
cleanup:
    for (unsigned index = 0; index < count; index++) {
        if (values[index].handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&values[index]);
        }
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source);
    return success;
}

int command_entity_display_text(void *entity, const NativeGstdString &text, bool output_to_speech) {
    if (!entity) {
        return 0;
    }
    NativeVector arguments{};
    auto **vtable = *static_cast<void ***>(entity);
    reinterpret_cast<void (*)(void *, const void *, const void *, bool)>(vtable[ENTITY_VTBL_SEND_MESSAGE])(
        entity, &text, &arguments, output_to_speech);
    return 1;
}
