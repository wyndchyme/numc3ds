#ifndef NUMC3DS_COMMAND_LINE_H
#define NUMC3DS_COMMAND_LINE_H

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace command_parser {

struct CommandMatch {
    unsigned length{};
    std::vector<std::string> names;
};

std::string canonical_command_line(const std::string &input);
bool is_slash_command(const std::string &input);
CommandMatch find_command(std::span<const std::string> names, const std::string &input);
CommandMatch find_possible_commands(std::span<const std::string> permitted_names, const std::string &input);
std::string matched_command_name(const CommandMatch &matches, const std::string &input);
unsigned argument_start_position(std::string_view input, std::string_view name);
std::vector<unsigned> argument_token_positions(const std::string &arguments, unsigned base);

}  // namespace command_parser

#endif
