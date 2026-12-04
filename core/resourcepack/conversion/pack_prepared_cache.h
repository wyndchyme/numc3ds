#ifndef NUMC3DS_PACK_PREPARED_CACHE_H
#define NUMC3DS_PACK_PREPARED_CACHE_H
#include "pack_native_prepare.h"
/* installed assets keep their cached identity until refresh or a manifest change */
int pack_prepared_cache_key(const char *directory, const char *uuid, const char *version, u32 revision, u8 key[32]);
int pack_prepared_cache_read(const char *directory, const u8 key[32], u8 digest[32], PackNativeInventory *inventory);
u32 pack_prepared_cache_size(const PackNativeInventory *inventory);
int pack_prepared_cache_write(const char *directory, const u8 key[32], const u8 digest[32],
                              const PackNativeInventory *inventory);
#endif
