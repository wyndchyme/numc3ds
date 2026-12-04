#include "map_instance.h"
#include "map_transform.h"
#include "../../seams.h"

using VertexFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float, float, float, float);

static void draw_foreground(MapInstance *instance) {
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);
    VertexFn vertex = reinterpret_cast<VertexFn>(SEAM_Tessellator_vertexUVFloats);
    if (!reinterpret_cast<int (*)(void *)>(SEAM_Tessellator_canRender)(tess)) {
        reinterpret_cast<void (*)(void *, void *, void *, int, int)>(SEAM_Mesh_renderTextured)(
            instance->foreground, instance->material, instance->texture, 0, 0);
        return;
    }
    reinterpret_cast<void (*)(void *, unsigned)>(SEAM_Tessellator_beginMaxVertices)(tess, 0);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_Tessellator_setFormat)(
        tess, reinterpret_cast<void *>(SEAM_Tessellator_format_PosUVColor));
    vertex(tess, 0, 128, -0.01f, 0, 1);
    vertex(tess, 128, 128, -0.01f, 1, 1);
    vertex(tess, 128, 0, -0.01f, 1, 0);
    vertex(tess, 0, 0, -0.01f, 0, 0);
    reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_Tessellator_drawMaterial)(tess, instance->material,
                                                                                      instance->texture);
}

void map_instance_draw(MapInstance *instance, const Color *light, int in_frame, int hide_markers) {
    MapTransform transform;
    map_transform_push(&transform);
    map_transform_translate(&transform, 0, 0, -0.02f);
    draw_foreground(instance);
    if (!hide_markers) {
        map_instance_draw_decorations(instance, light, in_frame);
    }
    map_transform_pop(&transform);
}
