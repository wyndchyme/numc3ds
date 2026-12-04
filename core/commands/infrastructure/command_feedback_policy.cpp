#include "../command_feedback.h"
#include "../../internal.h"

int command_feedback_enabled(void *level) {
    if (!level) {
        return 1;
    }
    void *rules = reinterpret_cast<void *(*)(void *)>(SEAM_Level_getGameRules)(level);
    if (!rules) {
        return 1;
    }
    void *rule = rule_dfs(rules_root(rules), "sendcommandfeedback");
    return rule ? rule_value_bool(rule) : 1;
}
