#ifndef NUMC3DS_CLIENT_AUTOMATION_COMMANDS_H
#define NUMC3DS_CLIENT_AUTOMATION_COMMANDS_H

#include <3ds/types.h>

u32 enableencryption(void *storage, void *origin, void *input, void *output);
u32 closewebsocket(void *storage, void *origin, void *input, void *output);
u32 getlocalplayername(void *storage, void *origin, void *input, void *output);

#endif
