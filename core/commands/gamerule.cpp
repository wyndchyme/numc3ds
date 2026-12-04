#include "world/gamerule_view.h"
#include "util/native_tree.h"
#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_packets.h"
#include "gamerule_query.h"

int cmd_gamerule(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    char value[48];
    void *rule;
    if (!context) {
        return fail_syntax();
    }
    void *rules = reinterpret_cast<void *(*)(void *)>(SEAM_Level_getGameRules)(level);
    if (!rules) {
        return fail_command(command_failed);
    }
    const char *name = native_bag_get_string(context->input_bag, "rule");
    if (!name || streq(native_schema_text(context->schema->name), "getter")) {
        return command_gamerule_query(rules, name, context->output_bag);
    }
    rule = rule_dfs(rules_root(rules), name);
    if (!rule) {
        const char *arguments[1] = {name};
        return fail_command_localized_args("commands.gamerule.norule", arguments, 1);
    }
    unsigned expected_type =
        streq(native_schema_text(context->schema->name), "setter") ? GAME_RULE_BOOL : GAME_RULE_INT;
    if (static_cast<GameRuleView *>(rule)->type != expected_type) {
        const char *arguments[1] = {name};
        return fail_command_localized_args("commands.gamerule.type.invalid", arguments, 1);
    }
    if (streq(native_schema_text(context->schema->name), "setter")) {
        int bool_value;
        if (!native_bag_get_bool(context->input_bag, "value", &bool_value)) {
            return fail_syntax();
        }
        copy_text(value, bool_value ? "true" : "false", sizeof(value) - 1);
    } else {
        unsigned length = 0;
        int int_value;
        if (!native_bag_get_int(context->input_bag, "value", &int_value)) {
            return fail_syntax();
        }
        if (int_value < 0) {
            return fail_number_too_small(int_value, 0);
        }
        if (int_value > 32767) {
            return fail_number_too_big(int_value, 32767);
        }
        value[0] = 0;
        append_int(value, sizeof(value), &length, int_value);
    }
    if (!gamerule_set(rules, name, value)) {
        const char *arguments[1] = {name};
        return fail_command_localized_args("commands.gamerule.norule", arguments, 1);
    }
    native_command_context_output_string("name", name);
    if (streq(native_schema_text(context->schema->name), "setter")) {
        int bool_value = streq(value, "true");
        native_command_context_output_bool("value", bool_value);
        command_packet_broadcast_gamerule_bool(level, name, bool_value);
    } else {
        int int_value = 0;
        native_bag_get_int(context->input_bag, "value", &int_value);
        native_command_context_output_int("value", int_value);
        command_packet_broadcast_gamerule_int(level, name, int_value);
    }
    return 1;
}
