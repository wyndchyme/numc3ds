#include "../internal.h"
#include "native_command_context.h"
#include "command_packets.h"
#include "native_property_bag.h"
int cmd_title(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    const char *op = native_schema_text(context->schema->name);
    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    if (!target) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    if (streq(op, "times")) {
        int fade_in, stay, fade_out;
        if (!native_bag_get_int(context->input_bag, "fadeIn", &fade_in) ||
            !native_bag_get_int(context->input_bag, "stay", &stay) ||
            !native_bag_get_int(context->input_bag, "fadeOut", &fade_out)) {
            return fail_syntax();
        }
        return command_packet_set_title(target, op, nullptr, fade_in, stay, fade_out) ? 1
                                                                                      : fail_command(command_failed);
    }
    const char *text = native_bag_get_string(context->input_bag, "titleText");
    if (!text) {
        text = "";
    }
    return command_packet_set_title(target, op, text, 0, 0, 0) ? 1 : fail_command(command_failed);
}
