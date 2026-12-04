#ifndef NUMC3DS_BLOCKED_CODE_H
#define NUMC3DS_BLOCKED_CODE_H

#include <3ds/types.h>

enum class BlockedRuntime { None, Asterium, CrafTR };

BlockedRuntime blocked_executable(const void *image, u32 size);
bool blocked_script_host(const void *image, u32 size);
u32 blocked_script_functions(const void *bytes, u32 size);
bool blocked_script_complete(u32 functions);

#endif
