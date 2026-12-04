#ifndef NUMC3DS_PACK_CONVERT_H
#define NUMC3DS_PACK_CONVERT_H
#include "../../rt.h"

struct PackConversion;
PackConversion *pack_convert_begin(const char *directory, const char *uuid, const char *version, const u8 *key,
                                   u32 key_length);
int pack_convert_step(PackConversion *conversion);
void pack_convert_close(PackConversion *conversion);

#endif
