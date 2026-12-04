#include "autocomplete_options.h"
#include <algorithm>
#include <tuple>

namespace command_parser {
namespace {

std::string trim(const std::string &text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char value) {
        return static_cast<char>(value >= 'A' && value <= 'Z' ? value + 'a' - 'A' : value);
    });
    return text;
}

std::string quoted(const std::string &text) {
    return '"' + text + '"';
}

}  // namespace

AutoCompleteInformation parameter_options(std::span<const IntellisenseParameter> parameters,
                                          std::span<const std::vector<std::string>> enumerations,
                                          std::span<const std::string> players, std::string fragment,
                                          unsigned input_length) {
    AutoCompleteInformation result;
    if (parameters.empty()) {
        return result;
    }
    fragment = trim(fragment);
    const unsigned original_length = fragment.size();
    const unsigned type = parameters.front().type;
    const bool quoted_input = !fragment.empty() && (fragment.front() == '"' || fragment.back() == '"');
    if (type == 7) {
        result.entries = {{"false", "", ""}, {"true", "", ""}};
    } else if (type == 6) {
        if (fragment.empty() || fragment == "@") {
            result.entries = {{"@a", "all players", ""},
                              {"@e", "all entities", ""},
                              {"@r", "random player(s)", ""},
                              {"@p", "nearest player", ""}};
        }
        if (fragment != "@") {
            for (const auto &name : players) {
                result.entries.push_back({name, "", quoted_input || name.contains(' ') ? quoted(name) : name});
            }
        }
    } else if (type == 3) {
        for (const auto &values : enumerations) {
            for (const auto &value : values) {
                if (std::ranges::find(result.entries, value, &AutoCompleteOption::text) == result.entries.end()) {
                    result.entries.push_back({value, "", quoted_input ? quoted(value) : value});
                }
            }
        }
    }
    if (quoted_input) {
        if (fragment.front() == '"') {
            fragment.erase(0, 1);
        } else if (fragment.back() == '"') {
            fragment.pop_back();
        }
    }
    fragment = trim(fragment);
    const auto needle = lower(fragment);
    std::erase_if(result.entries, [&](AutoCompleteOption &option) {
        const auto position = lower(option.text).find(needle);
        if (position == std::string::npos) {
            return true;
        }
        option.match_start = position;
        option.match_length = fragment.size();
        option.replacement_start = original_length <= input_length ? input_length - original_length : 0;
        return false;
    });
    std::ranges::sort(result.entries, [](const AutoCompleteOption &left, const AutoCompleteOption &right) {
        return std::tie(left.match_start, left.text) < std::tie(right.match_start, right.text);
    });
    result.valid = !result.entries.empty();
    result.parameter = parameters.front();
    return result;
}

}  // namespace command_parser
