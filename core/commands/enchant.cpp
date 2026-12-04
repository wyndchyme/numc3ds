#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "enchant_registry.h"
#include "native_callbacks.h"
#include "native_output.h"
int cmd_enchant(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int enchantment = 27;
    int level_value = 1;
    if (!context) {
        return fail_syntax();
    }
    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    if (!target) {
        return fail_command_localized("commands.generic.noTargetMatch");
    }
    const char *name = native_bag_get_string(context->input_bag, "enchantmentName");
    if (name) {
        enchantment = native_enchant_id_from_name(name);
    } else {
        native_bag_get_int(context->input_bag, "enchantmentId", &enchantment);
    }
    if (enchantment < 0 || enchantment > 26) {
        char value[16];
        unsigned length = 0;
        const char *arguments[1] = {value};
        value[0] = 0;
        append_int(value, sizeof(value), &length, enchantment);
        fail_command_localized_args("commands.enchant.notFound", arguments, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    int max_level = enchant_max_level(enchantment);
    native_bag_get_int(context->input_bag, "level", &level_value);
    if (level_value < 1) {
        fail_number_too_small(level_value, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (level_value > max_level) {
        fail_number_too_big(level_value, max_level);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    const int result = apply_enchant(level, target, enchantment, level_value);
    if (result != ENCHANT_APPLY_SUCCESS) {
        native_command_context_output_entities(result == ENCHANT_APPLY_NO_ITEM ? "noItemNames" : "failedNames", &target,
                                               1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_failWithoutFailMessage));
        return 0;
    }
    native_command_context_output_entities("playerNames", &target, 1);
    return 1;
}
