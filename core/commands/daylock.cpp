#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_packets.h"
int cmd_daylock(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int lock = 1;
    if (!context) {
        return fail_syntax();
    }
    void *rules = reinterpret_cast<void *(*)(void *)>(SEAM_Level_getGameRules)(level);
    if (!rules) {
        return fail_command(command_failed);
    }
    void *rule = rule_dfs(rules_root(rules), "dodaylightcycle");
    if (!rule) {
        return fail_command(command_failed);
    }
    native_bag_get_bool(context->input_bag, "lock", &lock);
    if (lock) {
        reinterpret_cast<LevelSetInt>(SEAM_Level_setTime)(level, 5000);
        command_packet_broadcast_time(level, 5000);
    }
    reinterpret_cast<RuleSetBoolFn>(SEAM_GameRule_setBool)(rule, !lock);
    command_packet_broadcast_gamerule_bool(level, "dodaylightcycle", !lock);
    return 1;
}
