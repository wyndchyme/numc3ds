#ifndef NUMC3DS_PACK_CACHE_H
#define NUMC3DS_PACK_CACHE_H

#include "../../rt.h"

enum { PACK_CACHE_PATH_BYTES = 256 };
struct PackCacheJob;

/* this cache stores converted archive assets, atlas compilation runs separately
   for the ordered pack stack and the selected native base textures */

int pack_cache_find(const char *uuid, const char *version, const u8 checksum[32], char path[PACK_CACHE_PATH_BYTES]);
int pack_cache_ready_directory(const char *path, const char *name);
int pack_cache_find_offer(const char *uuid, const char *version, char path[PACK_CACHE_PATH_BYTES]);
PackCacheJob *pack_cache_begin(const char *archive, const char *uuid, const char *version, const u8 checksum[32],
                               const u8 *key, u32 key_length);
int pack_cache_step(PackCacheJob *job);
const char *pack_cache_path(const PackCacheJob *job);
void pack_cache_close(PackCacheJob *job);

#endif
