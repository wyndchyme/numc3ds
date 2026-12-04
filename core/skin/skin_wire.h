#ifndef NUMC3DS_SKIN_WIRE_H
#define NUMC3DS_SKIN_WIRE_H

#include "skin_types.h"

inline constexpr char SKIN_WIRE_CUSTOM_SLIM_ID[] = "Standard_CustomSlim";

struct SkinWireAsset {
    numc3ds_u8 *bytes;
    u32 length;
    const char *skin_id;
    numc3ds_u8 slim;
    numc3ds_u8 is_custom_3d;
    numc3ds_u8 reserved[2];
    const char *geometry_name;
    numc3ds_u8 *geometry_data;
    u32 geometry_data_len;
};

int skin_wire_build(SkinWireAsset *asset);
int skin_wire_build_for_skin(void *skin, SkinWireAsset *asset);
void skin_wire_release(SkinWireAsset *asset);
int skin_wire_encode_3dst(const numc3ds_u8 *src_rgba, u32 width, u32 height, numc3ds_u8 *dst_3dst, u32 dst_capacity,
                          u32 *out_length);

#endif
