#include "../gamerule_query.h"
#include "../native_property_bag.h"
#include "../../internal.h"
#include "../../world/gamerule_view.h"
#include "../../util/native_tree.h"
#include "../../util/native_json.h"
#include <algorithm>
#include <charconv>
#include <exception>
#include <string>

namespace {

struct RuleValue {
    RuleValue() {
        reinterpret_cast<void (*)(void *, int)>(SEAM_Tag_constructByType)(&value, 0);
    }
    ~RuleValue() {
        native_json_release(&value);
    }
    RuleValue(const RuleValue &) = delete;
    RuleValue &operator=(const RuleValue &) = delete;
    alignas(8) NativeJsonValue value;
};

void encode_rule(NativeJsonValue &out, const GameRuleView &rule) {
    native_json_release(&out);
    if (rule.type == GAME_RULE_BOOL) {
        native_json_value_construct_bool(&out, rule.value.boolean != 0);
    } else if (rule.type == GAME_RULE_FLOAT) {
        native_json_value_construct_double(&out, rule.value.real);
    } else {
        native_json_value_construct_int(&out, rule.value.integer);
    }
}

void add_rule(NativeJsonValue &details, const char *name, const GameRuleView &rule) {
    RuleValue value;
    encode_rule(value.value, rule);
    native_json_value_assign(native_json_value_insert_cstring(&details, name), &value.value);
}

void list_rules(void *node, std::string &display, NativeJsonValue &details) {
    if (!node) {
        return;
    }
    const auto &entry = *static_cast<const GameRuleTreeNodeView *>(node);
    const auto &links = *static_cast<const NativeTreeNodeView *>(node);
    list_rules(links.left, display, details);
    if (entry.name) {
        if (!display.empty()) {
            display += ", ";
        }
        display += entry.name;
        add_rule(details, entry.name, entry.rule);
    }
    list_rules(links.right, display, details);
}

std::string styled(const NativeJsonValue &value) {
    NativeOwnedString encoded;
    native_json_value_write_string(encoded.out(), const_cast<NativeJsonValue *>(&value));
    const char *bytes;
    u32 length;
    return native_string_view(encoded.get(), &bytes, &length) ? std::string(bytes, length) : std::string{};
}

std::string display_value(const GameRuleView &rule) {
    if (rule.type == GAME_RULE_BOOL) {
        return rule.value.boolean ? "true" : "false";
    }
    char text[64];
    if (rule.type == GAME_RULE_INT) {
        const auto result = std::to_chars(text, text + sizeof(text), rule.value.integer);
        return std::string(text, result.ptr);
    }
    if (rule.type == GAME_RULE_FLOAT) {
        reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(
            text, sizeof(text), "%g", static_cast<double>(rule.value.real));
        return text;
    }
    return {};
}

}  // namespace

int command_gamerule_query(void *rules, const char *name, void *output) {
    try {
        RuleValue details;
        std::string display;
        if (!name) {
            list_rules(rules_root(rules), display, details.value);
        } else {
            std::string normalized(name);
            std::ranges::transform(normalized, normalized.begin(), [](unsigned char value) {
                return static_cast<char>(value >= 'A' && value <= 'Z' ? value + 'a' - 'A' : value);
            });
            const auto *rule = static_cast<const GameRuleView *>(rule_dfs(rules_root(rules), normalized.c_str()));
            if (!rule) {
                const char *arguments[] = {name};
                return fail_command_localized_args("commands.gamerule.norule", arguments, 1);
            }
            display = normalized + " = " + display_value(*rule);
            add_rule(details.value, normalized.c_str(), *rule);
        }
        const auto json = styled(details.value);
        native_bag_set_string(output, "displayString", display.c_str());
        native_bag_set_string(output, "details", json.c_str());
        return 1;
    } catch (const std::exception &) {
        return fail_command(command_failed);
    }
}
