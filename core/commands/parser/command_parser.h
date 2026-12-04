#ifndef NUMC3DS_COMMAND_PARSER_H
#define NUMC3DS_COMMAND_PARSER_H

#include "../server/server_command_definitions.h"
#include <span>

namespace server_commands {

struct Extraction {
    unsigned type{};
    std::vector<std::string> values;
    std::string match;
};

struct TestResult {
    unsigned status{};
    std::vector<Extraction> extractions;
    const Overload *overload{};
    std::string remaining;
};

std::string parameter_regex(const Definitions &definitions, const Parameter &parameter);
TestResult test_overload(const Definitions &definitions, const Overload &overload, const std::string &arguments);
std::vector<TestResult> scope_overloads(const Definitions &definitions, std::span<const Overload> overloads,
                                        const std::string &arguments);
void extract_inputs(void *parser, const NativeCommand &command, const char *name, const TestResult &result,
                    void *json);

}  // namespace server_commands

#endif
