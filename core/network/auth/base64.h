#ifndef NUMC3DS_BASE64_H
#define NUMC3DS_BASE64_H

#include <3ds/types.h>

int base64_encode(const u8 *input, u32 input_length, char *output, u32 output_capacity, u32 *output_length);
// Decodes through the first padding or non-alphabet byte, as MCPE's Util::base64_decode does
int base64_decode(const char *input, u32 length, u8 *output, u32 capacity, u32 *written);

#endif
