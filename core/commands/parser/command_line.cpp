#include "command_line.h"
#include <algorithm>
#include <regex>
#include <array>

namespace command_parser {
namespace {

CommandMatch match_names(std::span<const std::string> names, const std::string &input) {
    CommandMatch matches;
    unsigned shortest = 10000;
    for (const auto &name : names) {
        if (name.starts_with(input)) {
            matches.names.push_back(name);
            shortest = std::min(shortest, static_cast<unsigned>(input.size()));
        } else if (input.starts_with(name) && input.size() > name.size() && input[name.size()] == ' ') {
            matches.names.push_back(name);
            shortest = std::min(shortest, static_cast<unsigned>(name.size()));
        }
    }
    if (!matches.names.empty()) {
        matches.length = input.empty() ? 0 : shortest;
    }
    return matches;
}

}  // namespace

std::string canonical_command_line(const std::string &input) {
    const std::string normalized = std::regex_replace(input, std::regex(R"(\s+)"), " ");
    return std::regex_replace(normalized, std::regex(R"(^\s*\/\s*)"), "");
}

bool is_slash_command(const std::string &input) {
    return std::regex_match(input, std::regex(R"(\s*\/([^\s].*)?)"));
}

CommandMatch find_command(std::span<const std::string> names, const std::string &input) {
    std::string lowered = input;
    std::ranges::transform(lowered, lowered.begin(), [](unsigned char value) {
        return static_cast<char>(value >= 'A' && value <= 'Z' ? value + 'a' - 'A' : value);
    });
    return match_names(names, lowered);
}

CommandMatch find_possible_commands(std::span<const std::string> permitted_names, const std::string &input) {
    if (!is_slash_command(input)) {
        return {};
    }
    auto canonical = canonical_command_line(input);
    const auto first = canonical.find_first_not_of(" \t\r\n");
    canonical =
        first == std::string::npos ? "" : canonical.substr(first, canonical.find_last_not_of(" \t\r\n") - first + 1);
    return match_names(permitted_names, canonical);
}

std::string matched_command_name(const CommandMatch &matches, const std::string &input) {
    const auto canonical = canonical_command_line(input);
    for (const auto &name : matches.names) {
        if (canonical.starts_with(name)) {
            return name;
        }
    }
    return {};
}

unsigned argument_start_position(std::string_view input, std::string_view name) {
    std::size_t position = 0;
    for (std::size_t start = 0; start < name.size();) {
        const auto end = name.find(' ', start);
        const auto word = name.substr(start, end == std::string_view::npos ? end : end - start);
        const auto found = input.find(word, position);
        position = found == std::string_view::npos ? input.size() : found + word.size();
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    while (position < input.size() && (input[position] == ' ' || input[position] == '\t')) {
        position++;
    }
    return static_cast<unsigned>(position);
}

std::vector<unsigned> argument_token_positions(const std::string &arguments, unsigned base) {
    const std::array patterns{std::regex(R"(@.\[.*?\]\s*)"), std::regex(R"(@.\[.*)"),
                              std::regex(R"regex(("((?:[^"])|(?:\"))*?")\s*)regex"),
                              std::regex(R"regex(([^\s"])+\s*)regex"), std::regex(R"regex(".*)regex")};
    std::vector<unsigned> positions;
    std::size_t offset = 0;
    while (offset < arguments.size()) {
        while (offset < arguments.size() && arguments[offset] == ' ') {
            offset++;
        }
        const std::string tail = arguments.substr(offset);
        bool matched = false;
        for (const auto &pattern : patterns) {
            std::smatch match;
            if (std::regex_search(tail, match, pattern)) {
                positions.push_back(static_cast<unsigned>(offset) + base);
                offset += match.length();
                matched = true;
            }
        }
        if (!matched) {
            positions.push_back(static_cast<unsigned>(offset) + base);
            offset = arguments.size();
        }
    }
    return positions;
}

}  // namespace command_parser
