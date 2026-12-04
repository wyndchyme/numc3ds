#ifndef NUMC3DS_PACK_CATALOGUE_H
#define NUMC3DS_PACK_CATALOGUE_H

#include "../rt.h"
#include "../world_transfer/world_transfer_fs.h"

enum { PACK_CATALOGUE_LIMIT = 160, PACK_ID_CAPACITY = 64, PACK_BUILTIN_THEME_COUNT = 10 };
struct PackIdentity {
    char uuid[PACK_ID_CAPACITY];
    char version[PACK_ID_CAPACITY];
};
struct PackCatalogueEntry {
    PackIdentity identity;
    char name[128];
    char description[256];
    char icon[WT_FS_MAX_PATH];
    char directory[WT_FS_MAX_PATH];
    void *pack;
    u64 bytes;
    u32 icon_width, icon_height;
    int builtin_index;
    int base;
    int external;
    u32 modules;
};

enum { PACK_MODULE_RESOURCES = 1, PACK_MODULE_DATA = 2 };
u32 pack_manifest_module_types(void *manifest);

int pack_identity_parse(void *object, PackIdentity *identity);
int pack_version_parse(void *value, char *out, u32 capacity);
int pack_catalogue_refresh(void *game);
u32 pack_catalogue_count();
const PackCatalogueEntry *pack_catalogue_get(u32 index);
const PackCatalogueEntry *pack_catalogue_find(const PackIdentity *identity);
const PackCatalogueEntry *pack_catalogue_pack(void *pack);
const PackCatalogueEntry *pack_catalogue_builtin(int index);
u32 pack_catalogue_builtin_theme(int index);
void *pack_catalogue_repository();

#endif
