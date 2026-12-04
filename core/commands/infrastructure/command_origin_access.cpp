#include "commands/command_origin_vtable.h"
#include "../command_origin_access.h"
#include "../../internal.h"
#include "../../native_string.h"

using OriginPointerFn = void *(*)(void *);
using OriginBlockPositionFn = void (*)(int *, void *);
using OriginWorldPositionFn = NativeCommandWorldPosition(__attribute__((pcs("aapcs-vfp"))) *)(void *);
using OriginNameFn = void (*)(NativeGstdString *, void *);

static void **origin_vtable(void *origin) {
    return origin ? *static_cast<void ***>(origin) : nullptr;
}

void *native_command_origin_level(void *origin) {
    void **vtable = origin_vtable(origin);
    return vtable && vtable[COMMAND_ORIGIN_VTBL_LEVEL]
               ? reinterpret_cast<OriginPointerFn>(vtable[COMMAND_ORIGIN_VTBL_LEVEL])(origin)
               : nullptr;
}

void *native_command_origin_entity(void *origin) {
    void **vtable = origin_vtable(origin);
    return vtable && vtable[COMMAND_ORIGIN_VTBL_ENTITY]
               ? reinterpret_cast<OriginPointerFn>(vtable[COMMAND_ORIGIN_VTBL_ENTITY])(origin)
               : nullptr;
}

void *native_command_origin_block_source(void *origin) {
    void **vtable = origin_vtable(origin);
    return vtable && vtable[COMMAND_ORIGIN_VTBL_BLOCK_SOURCE]
               ? reinterpret_cast<OriginPointerFn>(vtable[COMMAND_ORIGIN_VTBL_BLOCK_SOURCE])(origin)
               : nullptr;
}

int native_command_origin_block_position(void *origin, int position[3]) {
    void **vtable = origin_vtable(origin);
    if (!vtable || !vtable[COMMAND_ORIGIN_VTBL_BLOCK_POSITION] || !position) {
        return 0;
    }
    reinterpret_cast<OriginBlockPositionFn>(vtable[COMMAND_ORIGIN_VTBL_BLOCK_POSITION])(position, origin);
    return 1;
}

int native_command_origin_world_position(void *origin, float position[3]) {
    void **vtable = origin_vtable(origin);
    NativeCommandWorldPosition result;
    if (!vtable || !vtable[COMMAND_ORIGIN_VTBL_WORLD_POSITION] || !position) {
        return 0;
    }
    result = reinterpret_cast<OriginWorldPositionFn>(vtable[COMMAND_ORIGIN_VTBL_WORLD_POSITION])(origin);
    position[0] = result.x;
    position[1] = result.y;
    position[2] = result.z;
    return 1;
}

void native_command_origin_name(void *origin, NativeGstdString *out) {
    void **vtable = origin_vtable(origin);
    if (vtable && vtable[COMMAND_ORIGIN_VTBL_NAME]) {
        reinterpret_cast<OriginNameFn>(vtable[COMMAND_ORIGIN_VTBL_NAME])(out, origin);
    } else {
        native_string_construct(out, "");
    }
}
