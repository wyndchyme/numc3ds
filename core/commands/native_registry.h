#ifndef NUMC3DS_NATIVE_COMMAND_REGISTRY_H
#define NUMC3DS_NATIVE_COMMAND_REGISTRY_H

#include "native_types.h"
#include "../../diagnostics/command_trace.h"

int native_registry_attach(void *minecraft_commands, void *game);
int native_registry_is_attached(void *minecraft_commands);
void native_registry_prepare_local_parser(void *parser, void *origin);
void *native_registry_commands_for_game(void *game);

#endif
