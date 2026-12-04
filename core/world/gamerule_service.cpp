#include "world/gamerule_view.h"
#include "util/native_tree.h"
#include "../seams.h"
#include "gamerule_service.h"
#include "../util/string_util.h"
#include "../util/math_util.h"
#include "../rt.h"
#include "../commands/command_error_service.h"
#include "../entity/selector_service.h"

void *rule_dfs(void *node, const char *name) {
    if (!node) {
        return nullptr;
    }
    char *key = static_cast<GameRuleTreeNodeView *>(node)->name;
    if (key && str_case_eq(key, name)) {
        return &static_cast<GameRuleTreeNodeView *>(node)->rule;
    }
    void *r = rule_dfs(static_cast<NativeTreeNodeView *>(node)->left, name);
    return r ? r : rule_dfs(static_cast<NativeTreeNodeView *>(node)->right, name);
}

void rule_print(char *out, unsigned capacity, unsigned *len, void *rule) {
    unsigned char type = static_cast<GameRuleView *>(rule)->type;
    if (type == GAME_RULE_BOOL) {
        append(out, capacity, len, static_cast<GameRuleView *>(rule)->value.boolean ? "true" : "false");
    } else if (type == GAME_RULE_FLOAT) {
        float f = static_cast<GameRuleView *>(rule)->value.real;
        append_int(out, capacity, len, static_cast<int>(f));
    } else {
        append_int(out, capacity, len, static_cast<GameRuleView *>(rule)->value.integer);
    }
}

void rule_walk(void *node, char *out, unsigned capacity, unsigned *len) {
    if (!node) {
        return;
    }
    rule_walk(static_cast<NativeTreeNodeView *>(node)->left, out, capacity, len);
    char *key = static_cast<GameRuleTreeNodeView *>(node)->name;
    if (key) {
        append(out, capacity, len, key);
        append(out, capacity, len, "=");
        rule_print(out, capacity, len, &static_cast<GameRuleTreeNodeView *>(node)->rule);
        append(out, capacity, len, " ");
    }
    rule_walk(static_cast<NativeTreeNodeView *>(node)->right, out, capacity, len);
}

void *rules_root(void *rules) {
    void *header = static_cast<NativeTreeView *>(rules)->sentinel;
    return header ? static_cast<NativeTreeNodeView *>(header)->parent : nullptr;
}

int gamerule_set(void *rules, const char *name, const char *value) {
    void *rule = rule_dfs(rules_root(rules), name);
    RuleSetBoolFn sb = reinterpret_cast<RuleSetBoolFn>(SEAM_GameRule_setBool);
    RuleSetIntFn si = reinterpret_cast<RuleSetIntFn>(SEAM_GameRule_setInt);
    RuleSetFloatFn sf = reinterpret_cast<RuleSetFloatFn>(SEAM_GameRule_setFloat);
    if (!rule) {
        return 0;
    }
    unsigned char type;
    type = static_cast<GameRuleView *>(rule)->type;
    if (type == GAME_RULE_BOOL) {
        sb(rule, streq(value, "true") || streq(value, "1"));
    } else if (type == GAME_RULE_FLOAT) {
        const char *q = value;
        float f = 0;
        if (!decimal(&q, 0, &f) || *q) {
            return 0;
        }
        sf(rule, f);
    } else if (type == GAME_RULE_INT) {
        const char *q = value;
        int v = 0;
        if (!integer(&q, &v) || *q) {
            return 0;
        }
        si(rule, v);
    } else {
        return 0;
    }
    return 1;
}

int gamerule_query_one(void *rules, const char *name) {
    void *rule = rule_dfs(rules_root(rules), name);
    char out[MAX_TEXT + 1];
    unsigned n = 0;
    if (!rule) {
        return 0;
    }
    out[0] = 0;
    append(out, sizeof(out), &n, name);
    append(out, sizeof(out), &n, " = ");
    rule_print(out, sizeof(out), &n, rule);
    result_text(out);
    return 1;
}

int rule_value_bool(void *rule) {
    if (static_cast<GameRuleView *>(rule)->type == GAME_RULE_BOOL) {
        return (static_cast<GameRuleView *>(rule))->value.boolean != 0;
    }
    return (static_cast<GameRuleView *>(rule))->value.integer != 0;
}
