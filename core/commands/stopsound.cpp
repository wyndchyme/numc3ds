#include "../internal.h"
#include "native_command_context.h"
#include "command_packets.h"
#include "native_property_bag.h"
#include "native_callbacks.h"

int cmd_stopsound(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *player = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    if (!player) {
        native_callback_set_error_result();
        return 0;
    }
    const char *sound = native_bag_get_string(context->input_bag, "sound");
    if (!sound) {
        sound = "";
    }
    int all = !sound[0];
    if (!command_packet_stop_sound(player, sound)) {
        return fail_command(command_failed);
    }
    native_command_context_output_string("sound", sound);
    native_command_context_output_entities("player", &player, 1);
    native_command_context_output_bool("one_sound", !all);
    native_command_context_output_bool("all_sounds", all);
    return 1;
}
