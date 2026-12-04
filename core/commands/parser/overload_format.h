#ifndef NUMC3DS_OVERLOAD_FORMAT_H
#define NUMC3DS_OVERLOAD_FORMAT_H

#include <string>
#include <vector>

namespace command_parser {

struct IntellisenseParameter {
    unsigned type;
    std::string name;
    bool optional{};
    bool main_target{};
    bool players_only{};
    bool allow_dead_players{};
    std::string enum_name{};
};

struct IntellisenseOverload {
    unsigned version;
    std::string command_name;
    std::string overload_name;
    std::string token;
    std::vector<IntellisenseParameter> input;
    std::string usage;
    std::vector<int> parameter_positions;
    unsigned required;
};

void format_overload(IntellisenseOverload &overload, bool colored);

}  // namespace command_parser

#endif
