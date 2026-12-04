#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_origin_access.h"
#include "command_chat_service.h"
int cmd_me(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    const char *action = native_bag_get_string(context->input_bag, "action");
    NativeOwnedString name, text(action ? action : "");
    native_command_origin_name(context->origin, name.out());
    if (!command_chat_emote(level, *name.get(), *text.get())) {
        return fail_command(command_failed);
    }
    return 1;
}
