#include "item/map_saved_data_view.h"
#include "../../seams.h"
#include "map_instance.h"
#include "map_texture.h"
#include "../../util/string_util.h"

using ResourceLocationCtorFn = void *(*)(void *, const char *, int);
using GstdStringCopyCtorFn = void *(*)(void *, void *);
using GstdStringConcatFn = void *(*)(void *, const char *, void *);
using GstdStringDtorFn = void (*)(void *);

int map_texture_resource(u32 resource[5], void *data) {
    char suuid[32], comb[32];
    if (!resource || !data) {
        return 0;
    }
    zero(suuid, sizeof(suuid));
    reinterpret_cast<GstdStringCopyCtorFn>(SEAM_gstd_string_copyCtor)(
        suuid, reinterpret_cast<u8 *>(&static_cast<MapSavedDataView *>(data)->id));
    zero(comb, sizeof(comb));
    reinterpret_cast<GstdStringConcatFn>(SEAM_gstd_string_concat)(
        comb, reinterpret_cast<const char *>(SEAM_InGamePlayScreen_mapTexturePrefix), suuid);
    const char *comb_str = *reinterpret_cast<const char **>(comb);
    if (!comb_str) {
        reinterpret_cast<GstdStringDtorFn>(SEAM_StrDtor)(comb);
        reinterpret_cast<GstdStringDtorFn>(SEAM_StrDtor)(suuid);
        return 0;
    }
    zero(resource, 5 * sizeof(u32));
    reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor)(resource, comb_str, 1);
    reinterpret_cast<GstdStringDtorFn>(SEAM_StrDtor)(comb);
    reinterpret_cast<GstdStringDtorFn>(SEAM_StrDtor)(suuid);
    return 1;
}

int map_instance_resource(u32 resource[5], void *data) {
    return map_texture_resource(resource, data);
}

static int write_map_pixels(void *texture, const u32 *pixels) {
    int changed = 0;

    if (!texture) {
        return 0;
    }
    void *image = reinterpret_cast<void *(*)(void *)>(SEAM_Texture_getImageContainer)(texture);
    if (!image || reinterpret_cast<u32>(image) < SEAM_Process_imageBase || !*static_cast<void **>(image)) {
        return 0;
    }
    u32 *destination = reinterpret_cast<u32 *(*)(void *, int, int)>(SEAM_Core_imageBuffer)(image, 0, 0);
    if (!destination || reinterpret_cast<u32>(destination) < SEAM_Process_imageBase) {
        return 0;
    }

    /* Bedrock MapInstance::updateTexture fills all 0x4000 pixels, the stock
       minimap's 127 * 128 copy leaves the final texture row untouched */
    for (unsigned int row = 0; row < 128u; row++) {
        for (unsigned column = 0; column < 128u; column++) {
            unsigned index = row * 128u + column;
            u32 color = pixels ? pixels[index] : 0u;
            if (!color) {
                color = 0x10000000u | (((row + column) & 1u) << 27);
            }
            if (destination[index] != color) {
                destination[index] = color;
                changed = 1;
            }
        }
    }
    if (changed || !reinterpret_cast<int (*)(const void *)>(SEAM_TextureBase_isCreated)(texture)) {
        reinterpret_cast<void (*)(void *)>(SEAM_Texture_flush)(texture);
    }
    return 1;
}

int map_texture_update(void *texture, void *data) {
    if (!data) {
        return 0;
    }
    const u32 *pixels;
    pixels = static_cast<MapSavedDataView *>(data)->pixels;
    return pixels ? write_map_pixels(texture, pixels) : 0;
}

int map_texture_fill_blank(void *texture) {
    return write_map_pixels(texture, nullptr);
}

void *map_texture_upload(void *group, const u32 resource[5], void *data) {
    if (!group || !resource || !data) {
        return nullptr;
    }
    void *texture = reinterpret_cast<void *(*)(void *, const u32 *)>(SEAM_TextureGroup_getTexture)(group, resource);
    if (!texture || texture == group || reinterpret_cast<u32>(texture) < SEAM_Process_imageBase) {
        texture = reinterpret_cast<void *(*)(void *, const u32 *, int, int)>(SEAM_TextureGroup_createEmptyTexture)(
            group, resource, 128, 128);
    }
    if (!texture || texture == group || reinterpret_cast<u32>(texture) < SEAM_Process_imageBase) {
        return nullptr;
    }
    return map_texture_update(texture, data) ? texture : nullptr;
}

int map_instance_update_texture(MapInstance *instance) {
    if (!instance || !instance->data || !instance->texture_group) {
        return 0;
    }
    if (!map_texture_upload(instance->texture_group, instance->resource, instance->data)) {
        return 0;
    }
    instance->dirty = 0;
    return 1;
}
