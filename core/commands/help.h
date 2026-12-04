#ifndef NUMC3DS_COMMAND_HELP_H
#define NUMC3DS_COMMAND_HELP_H

#include <3ds/types.h>

u32 help_by_name_v1(void *storage, void *origin, void *input, void *output);
u32 help_by_name_v2(void *storage, void *origin, void *input, void *output);
u32 help_by_page(void *storage, void *origin, void *input, void *output);

#endif
