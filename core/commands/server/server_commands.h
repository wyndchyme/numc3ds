#ifndef NUMC3DS_SERVER_COMMANDS_H
#define NUMC3DS_SERVER_COMMANDS_H

#include "../native_types.h"

namespace server_commands {
struct Definitions;
}

int server_commands_install();
bool server_commands_active(void *parser);
const server_commands::Definitions *server_command_definitions(void *parser);
void server_commands_reset();

#endif
