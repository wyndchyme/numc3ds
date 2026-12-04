#include "item/map_saved_data_view.h"
#include "../../seams.h"
#include "map_instance.h"
#include "map_transform.h"

enum {
    DECORATION_NODE_SHARED_CONTROL = 0x24,
    DECORATION_NODE_SHARED_OBJECT = 0x20,
};

using VertexFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float, float, float, float);

static int rendered_on_frame(unsigned type) {
    unsigned bit = (type - 1u) & 255u;
    return bit <= 14u && ((0x6001u >> bit) & 1u);
}

static void decoration_draw(MapInstance *instance, const u8 *decoration, const Color *light, unsigned index) {
    MapTransform transform;
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);
    const Color *tint = reinterpret_cast<const Color *>(decoration + 8);
    Color color = {light->r * tint->r, light->g * tint->g, light->b * tint->b, light->a * tint->a};
    unsigned type = decoration[4];
    float u = static_cast<float>(type % 4) * 0.25f;
    float v = static_cast<float>(type / 4) * 0.25f;
    VertexFn vertex = reinterpret_cast<VertexFn>(SEAM_Tessellator_vertexUVFloats);
    map_transform_push(&transform);
    map_transform_translate(&transform, static_cast<float>(static_cast<signed char>(decoration[5])) * 0.5f + 64.0f,
                            static_cast<float>(static_cast<signed char>(decoration[6])) * 0.5f + 64.0f,
                            static_cast<float>(index) * -0.02f);
    map_transform_rotate(&transform, static_cast<float>(static_cast<signed char>(decoration[7])) * 22.5f, 0, 0, 1);
    map_transform_scale(&transform, 4.0f);
    map_transform_translate(&transform, -0.125f, 0.125f, 0);
    reinterpret_cast<void (*)(void *, unsigned)>(SEAM_Tessellator_beginMaxVertices)(tess, 4);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_Tessellator_setFormat)(
        tess, reinterpret_cast<void *>(SEAM_Tessellator_format_PosUVColor));
    reinterpret_cast<void (*)(void *, const Color *)>(SEAM_Tessellator_color)(tess, &color);
    vertex(tess, -1, 1, 0, u, v);
    vertex(tess, 1, 1, 0, u + 0.25f, v);
    vertex(tess, 1, -1, 0, u + 0.25f, v + 0.25f);
    vertex(tess, -1, -1, 0, u, v + 0.25f);
    if (reinterpret_cast<int (*)(void *)>(SEAM_Tessellator_canRender)(tess)) {
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_Tessellator_drawMaterial)(
            tess, instance->marker_material, instance->icons);
    } else {
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_Tessellator_drawMaterialTexture)(
            tess, instance->marker_material, instance->icons);
    }
    map_transform_pop(&transform);
}

void map_instance_draw_decorations(MapInstance *instance, const Color *light, int in_frame) {
    MapSavedDataDecorationsView *view = static_cast<MapSavedDataDecorationsView *>(instance->data);
    u8 *entry = view->decorations_begin;
    u8 *end = view->decorations_end;
    unsigned index = 1;
    for (; entry != end; entry += 0x28) {
        void *control = *reinterpret_cast<void **>(entry + DECORATION_NODE_SHARED_CONTROL);
        const u8 *decoration = *reinterpret_cast<const u8 **>(entry + DECORATION_NODE_SHARED_OBJECT);
        if (!control || !decoration || !reinterpret_cast<int (*)(void *)>(SEAM_SharedOwner_isAlive)(control)) {
            continue;
        }
        if (in_frame && !rendered_on_frame(decoration[4])) {
            continue;
        }
        decoration_draw(instance, decoration, light, index++);
    }
}
