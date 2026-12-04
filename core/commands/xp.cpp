#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "native_callbacks.h"
#include "native_output.h"
int cmd_xp(void *player, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int amount;
    if (!context || !native_bag_get_int(context->input_bag, "amount", &amount)) {
        return fail_syntax();
    }
    void *target = native_bag_has(context->input_bag, "player")
                       ? native_bag_get_target_entity(context->origin, context->input_bag, "player")
                       : player;
    if (!target) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    int is_levels = streq(native_schema_text(context->schema->name), "byLevel");
    if (!is_levels && amount < 0) {
        fail_command_localized("commands.xp.failure.widthdrawXp");
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    const u32 add = is_levels ? SEAM_Player_addLevels : SEAM_Player_addExperience;
    reinterpret_cast<XpFn>(add)(target, amount);
    if (is_levels) {
        native_command_context_output_string(
            "message", amount < 0 ? "commands.xp.success.negative.levels" : "commands.xp.success.levels");
    }
    native_command_context_output_int("amount", amount);
    native_command_context_output_entities("player", &target, 1);
    return 1;
}
