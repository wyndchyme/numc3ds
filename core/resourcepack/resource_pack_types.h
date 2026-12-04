#ifndef NUMC3DS_RESOURCE_PACK_TYPES_H
#define NUMC3DS_RESOURCE_PACK_TYPES_H

#include <3ds/types.h>

using numc3ds_u8 = unsigned char;

constexpr char NUMC3DS_SDMC_RESOURCEPACKS_DIR[] = "sdmc:/Minecraft 3DS/ResourcePacks";
enum { NUMC3DS_MAX_RESOURCE_PACKS = 64 };

struct CustomResourcePackEntry {
    char path[256];
    char name[64];
    char uuid[64];
    char version[64];
    char description[128];
    char icon_path[256];
    void *pack_instance;
    u32 *resindex_hashes;
    u32 resindex_count;
    u32 pack_index;
    numc3ds_u8 is_romfs;
    numc3ds_u8 is_valid;
    numc3ds_u8 has_custom_resindex;
    numc3ds_u8 reserved;
};

#endif
