#ifndef NUMC3DS_CLIENT_COMMAND_REGISTRATION_H
#define NUMC3DS_CLIENT_COMMAND_REGISTRATION_H

#include "server_command_definitions.h"
#include "../native_schema.h"

namespace server_commands {

void load_native_overloads(const NativeCommand &command, std::vector<Overload> &out);
bool register_client_commands(Definitions &definitions, void *parser);

}  // namespace server_commands

#endif
