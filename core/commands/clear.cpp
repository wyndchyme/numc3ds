#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "inventory_mutation_service.h"
#include "item_validation_service.h"
#include "native_callbacks.h"
#include "native_output.h"
#include "../../entity/entity_display_name.h"
int cmd_clear(void *player, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int data = -1;
    int max_count = -1;
    int has_filter = 0;
    int removed = 0;
    void *item = nullptr;
    char removed_value[16];
    const char *removed_result[1] = {removed_value};
    unsigned length = 0;
    if (!context) {
        return fail_syntax();
    }
    const bool has_target = native_bag_has(context->input_bag, "player");
    void *target = has_target ? native_bag_get_target_entity(context->origin, context->input_bag, "player") : player;
    if (!target) {
        if (has_target) {
            native_callback_set_error_result();
            return 0;
        }
        const char *arguments[] = {"null"};
        return fail_command_localized_args("commands.clear.failure", arguments, 1);
    }
    const char *name = native_bag_get_string(context->input_bag, "itemName");
    if (has_target && name && name[0]) {
        has_filter = 1;
        native_bag_get_int(context->input_bag, "data", &data);
        native_bag_get_int(context->input_bag, "maxCount", &max_count);
        if (data < -1) {
            fail_number_too_small(data, -1);
            native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
            return 0;
        }
        item = item_from_arg(name);
        if (!item) {
            const char *arguments[1] = {name};
            fail_command_localized_args("commands.give.item.notFound", arguments, 1);
            native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
            return 0;
        }
        u32 instance[12];
        reinterpret_cast<ItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor)(instance, item, 1,
                                                                                 data < 0 ? 0x7fff : data);
        CommandItemValidation validation = command_item_validate_instance(instance);
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(instance);
        if (validation != COMMAND_ITEM_VALID) {
            const char *arguments[1] = {name};
            fail_command_localized_args(
                validation == COMMAND_ITEM_NOT_FOUND ? "commands.give.item.notFound" : "commands.give.item.invalid",
                arguments, 1);
            native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
            return 0;
        }
    }
    if (command_inventory_clear_players(&target, 1, item, data, max_count, &removed) < 0) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    NativeOwnedString player_name;
    entity_display_name(player_name.out(), target);
    if (has_filter && max_count == 0) {
        char suffix[32] = " (";
        length = 2;
        append_int(suffix, sizeof(suffix), &length, removed);
        append(suffix, sizeof(suffix), &length, ")");
        NativeOwnedString test_suffix(suffix), test_value;
        reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_gstd_string_operatorPlusString)(
            test_value.out(), player_name.get(), test_suffix.get());
        const char *test_result[] = {test_value.c_str()};
        native_command_context_output_strings("playerTest", test_result, 1);
        if (removed < 1) {
            const char *arguments[] = {player_name.c_str()};
            return fail_command_localized_args("commands.clear.failure.no.items", arguments, 1);
        }
        return 1;
    }
    if (has_filter && removed < 1) {
        const char *arguments[1] = {player_name.c_str()};
        return fail_command_localized_args("commands.clear.failure.no.items", arguments, 1);
    }
    removed_value[0] = 0;
    append_int(removed_value, sizeof(removed_value), &length, removed);
    native_command_context_output_entities("player", &target, 1);
    native_command_context_output_strings("itemsRemoved", removed_result, 1);
    return 1;
}
