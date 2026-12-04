
#include "selector_service.h"
#include "../util/string_util.h"
#include "../rt.h"

#include "entity_display_name.h"

void entity_name(void *entity, char *out, unsigned capacity) {
    if (!out || !capacity) {
        return;
    }
    NativeGstdString name{};
    entity_display_name(&name, entity);
    const char *bytes = nullptr;
    u32 length = 0;
    out[0] = 0;
    if (native_string_view(&name, &bytes, &length)) {
        copy_text(out, bytes, capacity - 1);
    }
    native_string_release(&name);
}

float entity_pos(void *e, int axis) {
    return *reinterpret_cast<float *>(static_cast<unsigned char *>(e) + SEAM_Entity_posOffset + axis * 4);
}
