#ifndef NUMC3DS_HOST_PACK_SOURCE_H
#define NUMC3DS_HOST_PACK_SOURCE_H
#include "pack_catalogue.h"
int host_pack_source_directory(const PackCatalogueEntry *pack, char *directory, u32 capacity);
int host_pack_source_key(const char *directory, const PackIdentity *identity, u64 bytes, u8 digest[32]);
#endif
