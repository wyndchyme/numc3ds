#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_origin_access.h"
#include "command_chat_service.h"
#include "native_callbacks.h"
int cmd_tell(void *, void *, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *recipient = native_bag_get_target_entity(context->origin, context->input_bag, "recipient");
    if (!recipient) {
        native_callback_set_error_result();
        return 0;
    }
    const char *message = native_bag_get_string(context->input_bag, "message");
    message = message ? message : "";
    NativeOwnedString sender, text(message);
    native_command_origin_name(context->origin, sender.out());
    if (!command_chat_whisper(game, recipient, *sender.get(), *text.get())) {
        return fail_command(command_failed);
    }
    native_command_context_output_entities("recipient", &recipient, 1);
    native_command_context_output_string("message", message);
    return 1;
}
