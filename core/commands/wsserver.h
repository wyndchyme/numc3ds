#ifndef NUMC3DS_COMMANDS_WSSERVER_H
#define NUMC3DS_COMMANDS_WSSERVER_H

#include <3ds/types.h>

u32 wsserver_validate(void *storage, void *origin, void *input, void *output);
u32 wsserver_connect(void *storage, void *origin, void *input, void *output);
u32 wsserver_complete(void *storage, void *origin, void *input, void *output);

#endif
