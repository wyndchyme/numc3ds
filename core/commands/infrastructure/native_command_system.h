#ifndef NUMC3DS_NATIVE_COMMAND_SYSTEM_H
#define NUMC3DS_NATIVE_COMMAND_SYSTEM_H

#include "../../rt.h"

int native_command_system_install_hook();
u32 native_command_execute_original(void *commands, void **origin, void *message, void *error);

#endif
