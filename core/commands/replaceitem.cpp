#include "../internal.h"
#include "native_command_context.h"
#include "native_callbacks.h"
#include "native_output.h"
#include "replace_item_service.h"
#include "block_position_service.h"
#include "native_property_bag.h"
#include "item_validation_service.h"

int cmd_replaceitem(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    const NativeJsonValue *components = nullptr;
    int position[3];
    int amount = 1;
    int data = 0;
    int maximum_slot = -1;
    ReplaceItemResult result;
    if (!context) {
        return fail_syntax();
    }
    NativeOwnedString component_error;
    const char *slot = native_bag_get_string(context->input_bag, "slotType");
    const char *item = native_bag_get_string(context->input_bag, "itemName");
    int slot_id;
    if (!slot || !item || !native_bag_get_int(context->input_bag, "slotId", &slot_id)) {
        return fail_syntax();
    }
    native_bag_get_int(context->input_bag, "amount", &amount);
    native_bag_get_int(context->input_bag, "data", &data);
    int maximum_amount = streq(native_schema_text(context->schema->name), "block") ? 32767 : 64;
    if (amount < 1) {
        return fail_number_too_small(amount, 1);
    }
    if (amount > maximum_amount) {
        return fail_number_too_big(amount, maximum_amount);
    }
    if (data < 0) {
        return fail_number_too_small(data, 0);
    }
    if (data > 32767) {
        return fail_number_too_big(data, 32767);
    }
    components = native_bag_get_json(context->input_bag, "components");
    void *requested_item = item_from_arg(item);
    if (!requested_item) {
        const char *arguments[1] = {item};
        return fail_command_localized_args("commands.give.item.notFound", arguments, 1);
    }
    u32 instance[12];
    reinterpret_cast<ItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor)(instance, requested_item, 1, data);
    CommandItemValidation validation = command_item_validate_instance(instance);
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(instance);
    if (validation != COMMAND_ITEM_VALID) {
        const char *arguments[1] = {item};
        return fail_command_localized_args(
            validation == COMMAND_ITEM_NOT_FOUND ? "commands.give.item.notFound" : "commands.give.item.invalid",
            arguments, 1);
    }
    if (streq(native_schema_text(context->schema->name), "block")) {
        void *source = native_command_context_block_source();
        if (!native_command_context_blockpos("position", position)) {
            return fail_syntax();
        }
        result = replace_item_block(source, position, slot, slot_id, item, amount, data, components, &maximum_slot,
                                    component_error.get());
        if (result == REPLACE_ITEM_BAD_COMPONENTS) {
            fail_command(component_error.c_str());
            native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
            return 0;
        }
        if (result == REPLACE_ITEM_NO_CONTAINER) {
            char formatted[48];
            const char *arguments[1] = {formatted};
            command_blockpos_to_string(position, formatted, sizeof(formatted));
            return fail_command_localized_args("commands.replaceitem.noContainer", arguments, 1);
        }
        if (result == REPLACE_ITEM_BAD_SLOT) {
            char requested[16], maximum[16];
            unsigned length = 0;
            const char *arguments[3] = {requested, "0", maximum};
            requested[0] = 0;
            append_int(requested, sizeof(requested), &length, slot_id);
            length = 0;
            maximum[0] = 0;
            append_int(maximum, sizeof(maximum), &length, maximum_slot);
            return fail_command_localized_args("commands.replaceitem.badSlotNumber", arguments, 3);
        }
        if (result != REPLACE_ITEM_OK) {
            char requested[16], count_text[16];
            unsigned length = 0;
            const char *arguments[4] = {slot, requested, count_text, strip_ns(item)};
            requested[0] = 0;
            append_int(requested, sizeof(requested), &length, slot_id);
            length = 0;
            count_text[0] = 0;
            append_int(count_text, sizeof(count_text), &length, amount);
            return fail_command_localized_args("commands.replaceitem.failed", arguments, 4);
        }
        native_command_context_output_string("slotType", slot);
        native_command_context_output_int("slotId", slot_id);
        native_command_context_output_int("count", amount);
        native_command_context_output_string("itemName", strip_ns(item));
        return 1;
    }
    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "target");
    if (!target) {
        native_callback_set_error_result();
        return 0;
    }
    result = replace_item_entity(target, slot, slot_id, item, amount, data, components, &maximum_slot,
                                 component_error.get());
    if (result == REPLACE_ITEM_BAD_COMPONENTS) {
        fail_command(component_error.c_str());
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (result != REPLACE_ITEM_OK) {
        char requested[16]{}, count_text[16]{}, maximum[16]{};
        unsigned length = 0;
        append_int(requested, sizeof(requested), &length, slot_id);
        length = 0;
        if (result == REPLACE_ITEM_BAD_SLOT) {
            append_int(maximum, sizeof(maximum), &length, maximum_slot);
            const char *arguments[] = {requested, "0", maximum};
            return fail_command_localized_args("commands.replaceitem.badSlotNumber", arguments, 3);
        }
        append_int(count_text, sizeof(count_text), &length, amount);
        const char *arguments[] = {slot, requested, count_text, strip_ns(item)};
        return fail_command_localized_args("commands.replaceitem.failed", arguments, 4);
    }
    native_command_context_output_string("slotType", slot);
    native_command_context_output_int("slotId", slot_id);
    native_command_context_output_int("count", amount);
    native_command_context_output_string("itemName", strip_ns(item));
    return 1;
}
