#ifndef NUMC3DS_COMMAND_ENUMS_H
#define NUMC3DS_COMMAND_ENUMS_H

#include "../server/server_command_definitions.h"
#include <span>

namespace command_parser {

std::vector<std::string> string_enum_values(void *parser, void *origin, const std::string &name);
void prepare_enums(void *parser, void *origin, std::span<const server_commands::Overload> overloads,
                   server_commands::Definitions &parsed);

}  // namespace command_parser

#endif
