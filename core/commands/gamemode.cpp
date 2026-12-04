#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "entity_classification.h"
#include "game_mode_service.h"
#include "native_callbacks.h"
#include "native_output.h"

int cmd_gamemode(void *player, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    char label[64];
    int mode = -1;
    if (!context) {
        return fail_syntax();
    }
    const char *mode_name = native_bag_get_string(context->input_bag, "gameMode");
    if (mode_name) {
        if (str_case_eq(mode_name, "survival") || str_case_eq(mode_name, "s")) {
            mode = 0;
        } else if (str_case_eq(mode_name, "creative") || str_case_eq(mode_name, "c")) {
            mode = 1;
        } else if (str_case_eq(mode_name, "adventure") || str_case_eq(mode_name, "a")) {
            mode = 2;
        }
    } else {
        native_bag_get_int(context->input_bag, "gameMode", &mode);
    }
    if (mode < 0 || mode > 2) {
        char number[16]{};
        unsigned length = 0;
        append_int(number, sizeof(number), &length, mode);
        const char *arguments[] = {mode_name ? mode_name : number};
        fail_command_localized_args("commands.gamemode.fail.invalid", arguments, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (!command_game_mode_label(label, sizeof(label), mode)) {
        return fail_syntax();
    }
    const bool has_target = native_bag_has(context->input_bag, "player");
    void *target = has_target ? native_bag_get_target_entity(context->origin, context->input_bag, "player") : player;
    if (!command_game_mode_apply(target, mode)) {
        return fail_command_localized("commands.gamemode.fail.invalidtarget");
    }
    native_command_context_output_string(
        "result", has_target ? "%commands.gamemode.success.other" : "%commands.gamemode.success.self");
    native_command_context_output_entities("player", &target, 1);
    native_command_context_output_string("gameMode", label);
    return 1;
}
