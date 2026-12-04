#include "overload_format.h"
#include <regex>

namespace command_parser {
namespace {

std::string type_name(unsigned type) {
    switch (type) {
        case 0:
            return "float";
        case 1:
            return "int";
        case 2:
        case 3:
        case 4:
            return "string";
        case 5:
        case 10:
            return "x y z";
        case 6:
            return "target";
        case 7:
            return "bool";
        case 8:
            return "rotation";
        case 9:
            return "result_list";
        case 11:
            return "components";
        default:
            return "";
    }
}

}  // namespace

void format_overload(IntellisenseOverload &overload, bool colored) {
    std::string token = overload.token;
    if (token.empty()) {
        for (unsigned index = 0; index < overload.input.size(); index++) {
            if (index) {
                token += ' ';
            }
            token += '{' + std::to_string(index) + '}';
        }
    }
    overload.usage = colored ? "\xc2\xa7\x62" : "";
    overload.usage += '/' + overload.command_name + ' ' + token;
    overload.parameter_positions.clear();
    for (unsigned index = 0; index < overload.input.size(); index++) {
        const auto &parameter = overload.input[index];
        const bool optional = index >= overload.required;
        const std::string replacement = std::string(optional ? "[" : "<") + parameter.name + ": " +
                                        type_name(parameter.type) + (optional ? "]" : ">");
        const std::regex pattern("\\{" + std::to_string(index) + "\\}");
        std::smatch match;
        if (std::regex_search(overload.usage, match, pattern)) {
            overload.parameter_positions.push_back(static_cast<int>(match.position()));
        }
        overload.usage = std::regex_replace(overload.usage, pattern, replacement);
    }
}

}  // namespace command_parser
