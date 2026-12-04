#ifndef NUMC3DS_SKIN_TYPES_H
#define NUMC3DS_SKIN_TYPES_H

#include <3ds/types.h>

using numc3ds_u8 = unsigned char;

enum {
    NUMC3DS_MAX_CUSTOM_SKINS = 64,
    NUMC3DS_MAX_PACK_SKINS = 64,
    NUMC3DS_MAX_LOADED_PACKS = 48,
};
/* geometry files loaded from the SD card at startup: one per skin pack and one per loose 3D skin */
constexpr int NUMC3DS_MAX_SD_GEOMETRY_FILES = NUMC3DS_MAX_LOADED_PACKS + NUMC3DS_MAX_CUSTOM_SKINS;
#define NUMC3DS_SKINS_DIR "sdmc:/Minecraft 3DS/skins"
#define NUMC3DS_SKIN_PACKS_DIR "sdmc:/Minecraft 3DS/SkinPacks"
#define NUMC3DS_ROMFS_SKIN_PACKS_DIR "resourcepacks/skins/skinpacks"
constexpr char NUMC3DS_MODELS_INI[] = "sdmc:/Minecraft 3DS/skins/models.ini";
constexpr char NUMC3DS_SKIN_PACK_NAME[] = "Custom Skins";

enum { SKIN_MODEL_REGULAR = 0, SKIN_MODEL_SLIM = 1, SKIN_MODEL_CUSTOM_3D = 2 };

struct CustomSkinEntry {
    char name[48];
    char texture_path[96];
    char geometry_path[96];
    char geometry_name[48];
    u32 model_type;
    u32 is_valid;
    void *skin_instance;
    void *texture_ptr;
    void *geometry_ptr;
};

#endif
