#include "chat_targets.h"
#include "../command_target_pattern.h"
#include "../command_csv.h"
#include "../native_property_bag.h"
#include "../../entity/entity_display_name.h"
#include "../../util/native_json.h"
#include <regex>

namespace command_parser {
namespace {

struct SelectorBag {
    u32 header[2]{};
    alignas(8) NativeJsonValue value;

    SelectorBag() {
        reinterpret_cast<void (*)(void *, int)>(SEAM_Tag_constructByType)(&value, 0);
    }
    ~SelectorBag() {
        native_json_release(&value);
    }
};
static_assert(offsetof(SelectorBag, value) == SEAM_CommandPropertyBag_jsonOffset);

struct ExpandedNames {
    NativeOwnedString prefix;
    NativeOwnedString previous;
    unsigned count{};
};

int append_name(void *user, void *entity) {
    auto &names = *static_cast<ExpandedNames *>(user);
    if (names.count) {
        command_append_csv(*names.prefix.get(), *names.previous.get());
    }
    entity_display_name(names.previous.out(), entity);
    names.count++;
    return 1;
}

bool expand_target(void *origin, void *level, std::string_view token, const std::regex &pattern, std::string &message) {
    std::match_results<std::string_view::const_iterator> match;
    if (!std::regex_match(token.begin(), token.end(), match, pattern)) {
        return false;
    }
    std::vector<std::unique_ptr<NativeOwnedString>> strings;
    std::vector<NativeGstdString> captures;
    captures.reserve(match.size());
    strings.reserve(match.size());
    for (const auto &capture : match) {
        strings.push_back(std::make_unique<NativeOwnedString>(capture.str().c_str()));
        captures.push_back(*strings.back()->get());
    }
    const auto first = reinterpret_cast<u32>(captures.data());
    const auto last = reinterpret_cast<u32>(captures.data() + captures.size());
    NativeCommandExtraction extraction{{first, last, last}, NATIVE_PARAM_TARGET, captures[1]};
    SelectorBag serialized, normalized, input;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_CommandTarget_serializeToken)(&serialized.value, &extraction);
    if (!reinterpret_cast<int (*)(void *, bool, const void *, void *)>(SEAM_CommandTarget_parseProperty)(
            level, false, &serialized.value, &normalized.value)) {
        return false;
    }
    constexpr char selector_key[] = "target";
    native_json_value_assign(native_json_value_insert_cstring(&input.value, selector_key), &normalized.value);
    ExpandedNames names;
    native_bag_visit_targets(origin, &input, selector_key, append_name, &names);
    if (names.count > 1) {
        message += names.prefix.c_str();
        message += " and ";
    }
    if (names.count) {
        message += names.previous.c_str();
    }
    return names.count != 0;
}

}  // namespace

std::string expand_chat_targets(void *origin, void *level, std::string_view message) {
    if (message.find('@') == std::string_view::npos) {
        return std::string(message);
    }
    const std::regex pattern(command_target_pattern);
    std::string expanded;
    expanded.reserve(message.size());
    while (!message.empty()) {
        if (message.front() == ' ') {
            expanded += ' ';
            message.remove_prefix(1);
            continue;
        }
        const auto token = message.substr(0, message.find(' '));
        if (token.front() != '@' || !expand_target(origin, level, token, pattern, expanded)) {
            expanded += token;
        }
        message.remove_prefix(token.size());
    }
    return expanded;
}

}  // namespace command_parser
