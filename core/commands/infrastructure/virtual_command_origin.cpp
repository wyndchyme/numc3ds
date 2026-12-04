#include "../virtual_command_origin.h"
#include "../command_origin_clone.h"
#include "../command_origin_vtable.h"
#include "command_origin_layout.h"

namespace {
NativeOwnedCommandOrigin construct(NativeOwnedCommandOrigin authority, NativeOwnedCommandOrigin context,
                                   const int position[3]) {
    if (!authority || !context) {
        return {};
    }
    void *memory = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector)(
        sizeof(NativeVirtualOriginView), reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return {};
    }
    auto *origin = static_cast<NativeVirtualOriginView *>(
        reinterpret_cast<void *(*)(void *)>(SEAM_CommandOrigin_baseCtor)(memory));
    if (!origin) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(memory);
        return {};
    }
    origin->base.vtable = reinterpret_cast<void **>(SEAM_VirtualCommandOrigin_vtable);
    for (unsigned axis = 0; axis < 3; ++axis) {
        origin->position[axis] = position[axis];
    }
    origin->context = context.release();
    origin->authority = authority.release();
    return NativeOwnedCommandOrigin(origin);
}
}  // namespace

int native_virtual_command_origin_begin(NativeVirtualCommandOriginScope *scope, void *base_origin, void *entity,
                                        void *level, const int position[3]) {
    if (!scope || !base_origin || !entity || !level || !position) {
        return 0;
    }
    scope->origin = nullptr;
    void *receiver = reinterpret_cast<void *(*)(void *)>(
        (*static_cast<void ***>(base_origin))[COMMAND_ORIGIN_VTBL_OUTPUT_RECEIVER])(base_origin);
    auto authority = native_command_origin_clone(receiver);
    auto context = native_command_origin_for_entity(entity);
    auto origin = construct(std::move(authority), std::move(context), position);
    scope->origin = origin.release();
    return scope->origin != nullptr;
}

void native_virtual_command_origin_clone(void **out, void *source) {
    const auto *original = static_cast<const NativeVirtualOriginView *>(source);
    void *context = original->context;
    const int type =
        reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(context))[COMMAND_ORIGIN_VTBL_TYPE])(context);
    if (type == 8) {
        context = static_cast<NativeVirtualOriginView *>(context)->context;
    }
    auto authority_copy = native_command_origin_clone(original->authority);
    auto context_copy = native_command_origin_clone(context);
    auto origin = construct(std::move(authority_copy), std::move(context_copy), original->position);
    *out = origin.release();
}

void native_virtual_command_origin_end(NativeVirtualCommandOriginScope *scope) {
    if (scope) {
        NativeOwnedCommandOrigin origin(scope->origin);
        scope->origin = nullptr;
    }
}

void *native_virtual_command_origin_get(const NativeVirtualCommandOriginScope *scope) {
    return scope ? scope->origin : nullptr;
}
