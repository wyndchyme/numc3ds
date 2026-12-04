#ifndef NUMC3DS_PACK_INPUT_CACHE_H
#define NUMC3DS_PACK_INPUT_CACHE_H
#include "../../rt.h"
void pack_input_cache_begin();
void pack_input_cache_end();
/* returned bytes remain borrowed until end, after all reader jobs join */
const u8 *pack_input_cache_find(const char *path, u32 bytes);
void pack_input_cache_store(const char *path, const void *bytes, u32 length);
#endif
