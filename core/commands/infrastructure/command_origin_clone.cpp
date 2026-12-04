#include "../command_origin_clone.h"
#include "../command_origin_vtable.h"
#include "../command_origin_access.h"
#include "../entity_classification.h"
#include "../virtual_command_origin.h"
#include "command_origin_layout.h"
#include "../../hook_manager.h"
#include "../../entity/entity_display_name.h"

namespace {
constexpr u32 entity_origin_size = 0x38;
using CloneFn = void (*)(void **, void *);

NativeOwnedCommandOrigin create_base(void **vtable, u32 size) {
    void *memory = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector)(
        size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return {};
    }
    auto *origin =
        static_cast<NativeEntityOriginView *>(reinterpret_cast<void *(*)(void *)>(SEAM_CommandOrigin_baseCtor)(memory));
    if (!origin) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(memory);
        return {};
    }
    origin->base.vtable = vtable;
    return NativeOwnedCommandOrigin(origin);
}

NativeOwnedCommandOrigin create_entity_origin(void *entity, void **vtable, u32 size) {
    const auto *id = reinterpret_cast<const u32 *(*)(void *)>(SEAM_Entity_getUniqueID)(entity);
    if (!id) {
        return {};
    }
    auto owner = create_base(vtable, size);
    if (!owner) {
        return {};
    }
    auto *origin = static_cast<NativeEntityOriginView *>(owner.get());
    origin->unique_id[0] = id[0];
    origin->unique_id[1] = id[1];
    origin->level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(entity);
    return owner;
}

void copy_request(void *destination, void *source) {
    auto *base = static_cast<NativeOriginBaseView *>(source);
    reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(destination))[COMMAND_ORIGIN_VTBL_SET_REQUEST_ID])(destination, base->request_data);
}

void clone_entity(void **out, void *source) {
    *out = nullptr;
    void *entity = native_command_origin_entity(source);
    if (!entity) {
        return;
    }
    auto clone = create_entity_origin(entity, *static_cast<void ***>(source), entity_origin_size);
    if (clone) {
        copy_request(clone.get(), source);
        *out = clone.release();
    }
}

void clone_automation_player(void **out, void *source) {
    *out = nullptr;
    void *entity = native_command_origin_entity(source);
    if (!entity) {
        return;
    }
    const auto *original = static_cast<const NativeAutomationPlayerOriginView *>(source);
    auto clone = native_automation_player_origin(entity, original->request_id);
    if (!clone) {
        return;
    }
    copy_request(clone.get(), source);
    *out = clone.release();
}

void clone_dev_console(void **out, void *source) {
    *out = nullptr;
    auto clone = create_base(*static_cast<void ***>(source), entity_origin_size);
    if (!clone) {
        return;
    }
    const auto *original = static_cast<const NativeEntityOriginView *>(source);
    auto *copy = static_cast<NativeEntityOriginView *>(clone.get());
    copy->unique_id[0] = original->unique_id[0];
    copy->unique_id[1] = original->unique_id[1];
    copy->level = original->level;
    copy_request(copy, source);
    *out = clone.release();
}

void clone_block(void **out, void *source) {
    *out = nullptr;
    const auto *original = static_cast<const NativeBlockOriginView *>(source);
    void *memory = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector)(
        sizeof(NativeBlockOriginView), reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return;
    }
    auto clone = NativeOwnedCommandOrigin(reinterpret_cast<void *(*)(void *, void *, const int *)>(
        SEAM_Vec3Option_ctorFirst)(memory, original->source, original->position));
    if (!clone) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(memory);
        return;
    }
    copy_request(clone.get(), source);
    *out = clone.release();
}

void clone_internal(void **out, void *) {
    // MCPE InternalCommandOrigin::clone returns an empty unique_ptr
    *out = nullptr;
}

void entity_name(u32 *out, void *origin) {
    entity_display_name(reinterpret_cast<NativeGstdString *>(out), native_command_origin_entity(origin));
}

void localized_name(u32 *out, const char *key) {
    u32 source = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&source, key, &scratch);
    reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(out, &source, nullptr);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source);
}

void dev_console_name(u32 *out, void *) {
    localized_name(out, "commands.origin.devconsole");
}

void automation_name(u32 *out, void *) {
    localized_name(out, "commands.origin.external");
}

void virtual_name(u32 *out, void *origin) {
    void *context = static_cast<NativeVirtualOriginView *>(origin)->context;
    reinterpret_cast<void (*)(u32 *, void *)>((*static_cast<void ***>(context))[COMMAND_ORIGIN_VTBL_NAME])(out,
                                                                                                           context);
}
}  // namespace

void NativeCommandOriginDeleter::operator()(void *origin) const {
    if (origin) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(origin))[COMMAND_ORIGIN_VTBL_DELETE])(origin);
    }
}

NativeOwnedCommandOrigin native_command_origin_clone(void *origin) {
    void *clone = nullptr;
    if (origin) {
        auto callback = reinterpret_cast<CloneFn>((*static_cast<void ***>(origin))[COMMAND_ORIGIN_VTBL_CLONE]);
        if (callback) {
            callback(&clone, origin);
        }
    }
    return NativeOwnedCommandOrigin(clone);
}

NativeOwnedCommandOrigin native_command_origin_for_entity(void *entity) {
    if (!entity) {
        return {};
    }
    const u32 vtable =
        command_entity_is_player(entity) ? SEAM_PlayerCommandOrigin_vtable : SEAM_EntityCommandOrigin_vtable;
    return create_entity_origin(entity, reinterpret_cast<void **>(vtable), entity_origin_size);
}

NativeOwnedCommandOrigin native_automation_player_origin(void *player, const NativeGstdString &request_id) {
    if (!player) {
        return {};
    }
    auto origin = create_entity_origin(player, reinterpret_cast<void **>(SEAM_AutomationPlayerCommandOrigin_vtable),
                                       sizeof(NativeAutomationPlayerOriginView));
    if (origin) {
        auto *view = static_cast<NativeAutomationPlayerOriginView *>(origin.get());
        reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&view->request_id, &request_id);
        view->permission = reinterpret_cast<u8 (*)(void *)>(SEAM_Player_getPermissionsLevel)(player);
    }
    return origin;
}

int command_origin_clone_install() {
    struct CloneRegistration {
        u32 vtable;
        CloneFn clone;
        void (*name)(u32 *, void *);
    };
    const CloneRegistration registrations[] = {
        {SEAM_PlayerCommandOrigin_vtable, clone_entity, entity_name},
        {SEAM_EntityCommandOrigin_vtable, clone_entity, entity_name},
        {SEAM_DevConsoleCommandOrigin_vtable, clone_dev_console, dev_console_name},
        {SEAM_AutomationPlayerCommandOrigin_vtable, clone_automation_player, automation_name},
        {SEAM_BlockCommandOrigin_vtable, clone_block, nullptr},
        {SEAM_VirtualCommandOrigin_vtable, native_virtual_command_origin_clone, virtual_name},
        {SEAM_InternalCommandOrigin_vtable, clone_internal, nullptr},
    };
    for (const auto &entry : registrations) {
        int result = hook_manager_patch_pointer(entry.vtable + COMMAND_ORIGIN_VTBL_CLONE * sizeof(void *), 0,
                                                reinterpret_cast<u32>(entry.clone));
        if (result) {
            return result;
        }
        if (entry.name) {
            result = hook_manager_patch_pointer(entry.vtable + COMMAND_ORIGIN_VTBL_NAME * sizeof(void *), 0,
                                                reinterpret_cast<u32>(entry.name));
            if (result) {
                return result;
            }
        }
    }
    return 0;
}
