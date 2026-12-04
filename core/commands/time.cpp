#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_packets.h"
#include "command_localization.h"
#include <bit>

int cmd_time(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int output_time;
    char output[MAX_TEXT + 1], number[16];
    unsigned length = 0;
    if (!context) {
        return fail_syntax();
    }
    int now = reinterpret_cast<LevelGetInt>(SEAM_Level_getTime)(level);
    const char *prefix;
    prefix = native_schema_text(context->schema->prefix);
    int value = 0;
    if (streq(prefix, "add")) {
        native_bag_get_int(context->input_bag, "amount", &value);
        now = std::bit_cast<int>(static_cast<u32>(now) + static_cast<u32>(value));
        reinterpret_cast<LevelSetInt>(SEAM_Level_setTime)(level, now);
        command_packet_broadcast_time(level, now);
        native_command_context_output_int("time", value);
        native_command_context_output_string("message_format", "commands.time.added");
        return 1;
    }
    const char *value_name = native_bag_get_string(context->input_bag, "time");
    if (value_name && streq(prefix, "query")) {
        const char *key;
        const char *arguments[1] = {number};
        if (str_case_eq(value_name, "daytime")) {
            value = now % 24000;
            key = "commands.time.query.daytime";
        } else if (str_case_eq(value_name, "day")) {
            value = now / 24000;
            key = "commands.time.query.day";
        } else if (str_case_eq(value_name, "gametime")) {
            value = now;
            key = "commands.time.query.gametime";
        } else {
            return fail_syntax();
        }
        number[0] = 0;
        length = 0;
        append_int(number, sizeof(number), &length, value);
        if (!command_localize(output, sizeof(output), key, arguments, 1)) {
            copy_text(output, key, sizeof(output) - 1);
        }
        native_command_context_output_string("body", output);
        return 1;
    }
    if (value_name) {
        if (str_case_eq(value_name, "day")) {
            value = 1000;
        } else if (str_case_eq(value_name, "night")) {
            value = 13000;
        } else {
            return fail_syntax();
        }
        output_time = value;
    } else {
        native_bag_get_int(context->input_bag, "time", &value);
        output_time = std::bit_cast<int>(static_cast<u32>((now / 24000) * 24000) + static_cast<u32>(value));
    }
    value = std::bit_cast<int>(static_cast<u32>((now / 24000) * 24000) + static_cast<u32>(value));
    reinterpret_cast<LevelSetInt>(SEAM_Level_setTime)(level, value);
    command_packet_broadcast_time(level, value);
    native_command_context_output_int("time", output_time);
    return 1;
}
