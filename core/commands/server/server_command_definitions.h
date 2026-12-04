#ifndef NUMC3DS_SERVER_COMMAND_DEFINITIONS_H
#define NUMC3DS_SERVER_COMMAND_DEFINITIONS_H

#include "../native_types.h"
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace server_commands {

struct Parameter {
    std::string name;
    std::string enum_name;
    u32 type{};
    bool optional{};
    bool main_target{};
    bool players_only{};
    bool allow_dead_players{};
};

struct Overload {
    NativeCommandOverload *native{};
    std::string tokens;
    std::vector<Parameter> input;
    std::vector<Parameter> output;
    unsigned required{};
};

struct Version {
    NativeSharedCommand native{};
    std::vector<Overload> overloads;
    Version() = default;
    Version(const Version &) = delete;
    Version &operator=(const Version &) = delete;
    ~Version();
};

struct Definitions {
    std::map<std::string, std::vector<std::unique_ptr<Version>>, std::less<>> commands;
    std::map<std::string, std::string, std::less<>> aliases;
    std::map<std::string, std::vector<std::string>> enums;
    unsigned next_enum{};
};

bool load_definitions(Definitions &definitions, const NativeGstdString &json);
const Version *get_command(const Definitions &definitions, std::string_view name, unsigned version = 0);

}  // namespace server_commands

#endif
