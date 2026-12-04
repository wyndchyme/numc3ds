#include "../internal.h"
#include "command_feedback.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_origin_access.h"
#include "command_chat_service.h"
#include "parser/chat_targets.h"
#include <exception>
int cmd_say(void *, void *level, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    const char *message = native_bag_get_string(context->input_bag, "message");
    message = message ? message : "";
    NativeOwnedString sender;
    native_command_origin_name(context->origin, sender.out());
    try {
        const auto expanded = command_parser::expand_chat_targets(context->origin, level, message);
        NativeOwnedString text(expanded.c_str());
        if (!command_chat_announcement(game, level, *sender.get(), *text.get())) {
            return fail_command(command_failed);
        }
    } catch (const std::exception &) {
        return fail_command(command_failed);
    }
    native_command_context_output_string("message", message);
    return 1;
}
