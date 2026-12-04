#ifndef NUMC3DS_JSON_LIMITS_H
#define NUMC3DS_JSON_LIMITS_H

#include "../rt.h"

/* checks resource limits before entering the native recursive parser */
int json_limits_validate(const u8 *bytes, u32 length, u32 max_depth, u32 max_tokens);

#endif
