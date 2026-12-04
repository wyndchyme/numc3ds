#include "../internal.h"
#include "native_command_context.h"
#include "native_callbacks.h"
#include "native_output.h"
#include "item_components.h"
#include "item_validation_service.h"
#include "inventory_action_service.h"
#include "native_property_bag.h"
#include "command_item_name.h"
#include "command_feedback.h"
#include "entity_message_service.h"
#include "../../diagnostics/map_trace.h"
namespace {

class ItemInstanceOwner {
   public:
    ItemInstanceOwner(void *item, int data) {
        reinterpret_cast<ItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor)(storage_, item, 1, data);
    }
    ~ItemInstanceOwner() {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(storage_);
    }
    ItemInstanceOwner(const ItemInstanceOwner &) = delete;
    ItemInstanceOwner &operator=(const ItemInstanceOwner &) = delete;
    void *get() {
        return storage_;
    }

   private:
    alignas(8) u32 storage_[12];
};

}  // namespace

int cmd_give(void *player, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    const NativeJsonValue *components = nullptr;
    char display_name[1024] = {};
    int count = 1;
    int data = 0;
    alignas(8) u32 inst[12];
    if (!context) {
        return fail_syntax();
    }
    NativeOwnedString component_error;
    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    const char *name = native_bag_get_string(context->input_bag, "itemName");
    if (!target) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    if (!name) {
        return fail_syntax();
    }
    void *item = item_from_arg(name);
    map_log3('G', reinterpret_cast<unsigned>(item), reinterpret_cast<unsigned>(target));
    map_log3('g', 1, reinterpret_cast<unsigned>(player));
    if (!item) {
        const char *arguments[1] = {name};
        fail_command_localized_args("commands.give.item.notFound", arguments, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    native_bag_get_int(context->input_bag, "amount", &count);
    if (count < 1) {
        fail_number_too_small(count, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (count > 32767) {
        fail_number_too_big(count, 32767);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (native_bag_has(context->input_bag, "data")) {
        native_bag_get_int(context->input_bag, "data", &data);
    } else if (streq(strip_ns(name), "locator_map") || streq(strip_ns(name), "empty_locator_map")) {
        data = 2;
    }
    components = native_bag_get_json(context->input_bag, "components");
    ItemInstanceOwner prototype(item, data);
    const CommandItemValidation validation = command_item_validate_instance(prototype.get());
    if (validation != COMMAND_ITEM_VALID) {
        const char *arguments[] = {name};
        fail_command_localized_args(
            validation == COMMAND_ITEM_NOT_FOUND ? "commands.give.item.notFound" : "commands.give.item.invalid",
            arguments, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (!command_item_components_apply(prototype.get(), components, component_error.get())) {
        fail_command(component_error.c_str());
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (!command_item_display_name(prototype.get(), display_name, sizeof(display_name))) {
        return fail_command(command_failed);
    }
    const int max_stack =
        reinterpret_cast<ItemInstanceGetMaxStackFn>(SEAM_ItemInstance_getMaxStackSize)(prototype.get());
    if (max_stack < 1 || max_stack > 255) {
        return fail_command(command_failed);
    }
    for (int remaining = count; remaining > 0;) {
        const int chunk = remaining < max_stack ? remaining : max_stack;
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyCtor)(inst, prototype.get());
        reinterpret_cast<void (*)(void *, int)>(SEAM_ItemInstance_setStackSize)(inst, chunk);
        const bool given = command_inventory_action_give(level, target, inst);
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(inst);
        if (!given) {
            return fail_command(command_failed);
        }
        remaining -= chunk;
    }
    if (command_feedback_enabled(level)) {
        char amount[16]{};
        unsigned length = 0;
        append_int(amount, sizeof(amount), &length, count);
        const char *arguments[] = {display_name, amount};
        command_entity_display_localizable(target, "commands.give.successRecipient", arguments, 2);
    }
    native_command_context_output_string("itemName", display_name);
    native_command_context_output_int("itemAmount", count);
    native_command_context_output_entities("playerName", &target, 1);
    return 1;
}
