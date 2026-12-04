#include "../client_automation_origin.h"
#include "../command_origin_vtable.h"
#include "../command_origin_access.h"
#include "../native_types.h"
#include "command_origin_layout.h"
#include <array>

namespace {

struct alignas(8) ClientAutomationOrigin {
    NativeOriginBaseView base;
    NativeGstdString request_id;
};

static_assert(offsetof(ClientAutomationOrigin, request_id) == 0x28);
static_assert(sizeof(ClientAutomationOrigin) == 0x30);

constinit std::array<void *, 20> origin_vtable{};

void destroy(ClientAutomationOrigin *origin) {
    native_string_release(&origin->request_id);
    origin->base.vtable = reinterpret_cast<void **>(SEAM_CommandOrigin_vtable);
}

void delete_origin(ClientAutomationOrigin *origin) {
    destroy(origin);
    reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(origin);
}

const NativeGstdString *request_id(ClientAutomationOrigin *origin) {
    return &origin->request_id;
}

void name(NativeGstdString *out, void *) {
    NativeGstdString key;
    native_string_construct(&key, "commands.origin.external");
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_Localization_get)(out, &key, nullptr);
    native_string_release(&key);
}

void zero_position(u32 out[3], void *) {
    zero(out, sizeof(u32) * 3);
}

NativeCommandWorldPosition __attribute__((pcs("aapcs-vfp"))) zero_world_position(void *) {
    return {};
}

void *no_context(void *) {
    return nullptr;
}

u32 permission(void *) {
    return 3;
}

u32 type(void *) {
    return 5;
}

bool hidden_commands(void *) {
    return true;
}

bool can_run(void *, const NativeCommand *command) {
    return command->player_origin_policy == 1 || command->player_origin_policy == 2;
}

void to_data(void *out, ClientAutomationOrigin *origin) {
    reinterpret_cast<void (*)(void *)>(SEAM_CommandOriginData_ctor)(out);
    *static_cast<u8 *>(out) = type(origin);
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_StrAssign)(static_cast<u8 *>(out) + 4, &origin->request_id);
}

void clone(void **out, ClientAutomationOrigin *origin) {
    auto copy = native_client_automation_origin(origin->request_id);
    if (copy) {
        reinterpret_cast<void (*)(void *, const void *)>(origin_vtable[COMMAND_ORIGIN_VTBL_SET_REQUEST_ID])(
            copy.get(), origin->base.request_data);
    }
    *out = copy.release();
}

void initialize_vtable() {
    if (origin_vtable[COMMAND_ORIGIN_VTBL_DELETE]) {
        return;
    }
    cp(origin_vtable.data(), reinterpret_cast<const void *>(SEAM_CommandOrigin_vtable), sizeof(origin_vtable));
    origin_vtable[0] = reinterpret_cast<void *>(destroy);
    origin_vtable[COMMAND_ORIGIN_VTBL_DELETE] = reinterpret_cast<void *>(delete_origin);
    origin_vtable[COMMAND_ORIGIN_VTBL_REQUEST_ID] = reinterpret_cast<void *>(request_id);
    origin_vtable[COMMAND_ORIGIN_VTBL_NAME] = reinterpret_cast<void *>(name);
    origin_vtable[COMMAND_ORIGIN_VTBL_BLOCK_POSITION] = reinterpret_cast<void *>(zero_position);
    origin_vtable[COMMAND_ORIGIN_VTBL_WORLD_POSITION] = reinterpret_cast<void *>(zero_world_position);
    origin_vtable[COMMAND_ORIGIN_VTBL_LEVEL] = reinterpret_cast<void *>(no_context);
    origin_vtable[COMMAND_ORIGIN_VTBL_ENTITY] = reinterpret_cast<void *>(no_context);
    origin_vtable[COMMAND_ORIGIN_VTBL_BLOCK_SOURCE] = reinterpret_cast<void *>(no_context);
    origin_vtable[COMMAND_ORIGIN_VTBL_PERMISSION] = reinterpret_cast<void *>(permission);
    origin_vtable[COMMAND_ORIGIN_VTBL_CLONE] = reinterpret_cast<void *>(clone);
    origin_vtable[COMMAND_ORIGIN_VTBL_HIDDEN_COMMANDS] = reinterpret_cast<void *>(hidden_commands);
    origin_vtable[COMMAND_ORIGIN_VTBL_CAN_RUN_COMMAND] = reinterpret_cast<void *>(can_run);
    origin_vtable[COMMAND_ORIGIN_VTBL_TYPE] = reinterpret_cast<void *>(type);
    origin_vtable[COMMAND_ORIGIN_VTBL_TO_DATA] = reinterpret_cast<void *>(to_data);
}

}  // namespace

NativeOwnedCommandOrigin native_client_automation_origin(const NativeGstdString &request_id) {
    initialize_vtable();
    void *memory = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector)(
        sizeof(ClientAutomationOrigin), reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return {};
    }
    auto *origin = static_cast<ClientAutomationOrigin *>(memory);
    reinterpret_cast<void (*)(void *)>(SEAM_CommandOrigin_baseCtor)(origin);
    origin->base.vtable = origin_vtable.data();
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&origin->request_id, &request_id);
    return NativeOwnedCommandOrigin(origin);
}
