#include "map_instance.h"
#include "../../seams.h"
#include "../../util/string_util.h"

enum {
    MAP_RENDERER_TEXTURE_GROUP = 0xA8,
    MAP_RENDERER_ICONS = 0xC8,
    MAP_RENDERER_MATERIAL = 0x64,
    MAP_RENDERER_FOREGROUND = 0x170,
    MAP_RENDERER_FONT = 0x814,
    ENTITY_RENDERER_TEXTURE_GROUP = 0x28,
    ENTITY_RENDERER_MATERIAL_GROUP = 0x40,
};

static void material_create(u32 *material, void *group, const char *name) {
    u32 text;
    make_str(&text, name);
    reinterpret_cast<void (*)(void *, void *, const u32 *)>(SEAM_MaterialPtr_ctor)(material, group, &text);
    drop_str(&text);
}

MapInstance *map_instance_create(void *renderer, void *data) {
    if (!renderer || !data) {
        return nullptr;
    }
    MapInstance *instance =
        static_cast<MapInstance *>(reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(sizeof(MapInstance)));
    if (!instance) {
        return nullptr;
    }
    zero(instance, sizeof(*instance));
    instance->data = data;
    instance->texture_group = *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + MAP_RENDERER_TEXTURE_GROUP);
    instance->icons = static_cast<u8 *>(renderer) + MAP_RENDERER_ICONS;
    instance->material = static_cast<void *>(static_cast<u8 *>(renderer) + MAP_RENDERER_MATERIAL);
    instance->foreground = static_cast<u8 *>(renderer) + MAP_RENDERER_FOREGROUND;
    instance->font = *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + MAP_RENDERER_FONT);
    if (!instance->texture_group || !instance->material ||
        reinterpret_cast<u32>(instance->texture_group) < 0x00100000u ||
        reinterpret_cast<u32>(instance->material) < 0x00100000u) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(instance);
        return nullptr;
    }
    void *group = *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + ENTITY_RENDERER_TEXTURE_GROUP);
    if (!group || reinterpret_cast<u32>(group) < SEAM_Process_imageBase) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(instance);
        return nullptr;
    }
    material_create(instance->marker_material, group, "entity_alphatest");
    material_create(instance->label_material,
                    *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + ENTITY_RENDERER_MATERIAL_GROUP),
                    "name_tag_depth_tested");
    if (!map_instance_resource(instance->resource, data)) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(instance);
        return nullptr;
    }
    reinterpret_cast<void *(*)(void *, void *, int, int)>(SEAM_TextureGroup_createEmptyTexture)(
        instance->texture_group, instance->resource, 128, 128);
    reinterpret_cast<void *(*)(void *, void *, void *, int)>(SEAM_TexturePtr_ctorResource)(
        instance->texture, instance->texture_group, instance->resource, 0);
    instance->dirty = 1;
    return instance;
}
