#include "bottom_status.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include <algorithm>

namespace {
struct ComponentPosition {
    void *vtable;
    void *game;
    int x;
    int y;
};
static_assert(offsetof(ComponentPosition, y) == 0xC);

struct Placement {
    void *component;
    int edge;
    int y;
    bool align_right;
};

using Vertex = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float, float, float, float);
constinit Placement placement{};

int scaled_pixel(int value) {
    return value < 0 ? -((-value * 3 + 2) / 4) : (value * 3 + 2) / 4;
}
}  // namespace

void bottom_status_render(void *component, int edge, int y, bool align_right) {
    if (!component) {
        return;
    }
    const Placement previous = placement;
    placement = {component, edge, y, align_right};
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(component))[3])(component);
    placement = previous;
}

void bottom_status_draw(void *component, void *texture, const HudQuadVector *quads) {
    if (placement.component != component) {
        reinterpret_cast<void (*)(void *, void *, const HudQuadVector *)>(SEAM_HudComponent_drawQuads)(component,
                                                                                                       texture, quads);
        return;
    }
    if (!quads->begin || quads->begin == quads->end) {
        return;
    }
    int left = quads->begin->x;
    int right = left + quads->begin->width;
    for (const HudQuad *quad = quads->begin; quad != quads->end; quad++) {
        left = std::min(left, quad->x);
        right = std::max(right, quad->x + quad->width);
    }
    const int x = placement.align_right ? placement.edge - scaled_pixel(right - left) : placement.edge;
    const int original_y = static_cast<const ComponentPosition *>(component)->y;
    void *tessellator = reinterpret_cast<void *>(SEAM_UiTessellator);
    reinterpret_cast<void (*)(void *, unsigned)>(SEAM_Tessellator_beginMaxVertices)(
        tessellator, static_cast<unsigned>(quads->end - quads->begin) * 4);
    const auto vertex = reinterpret_cast<Vertex>(SEAM_Tessellator_vertexUVFloats);
    for (const HudQuad *quad = quads->begin; quad != quads->end; quad++) {
        const float x0 = static_cast<float>(x + scaled_pixel(quad->x - left));
        const float x1 = static_cast<float>(x + scaled_pixel(quad->x + quad->width - left));
        const float y0 = static_cast<float>(placement.y + scaled_pixel(quad->y - original_y));
        const float y1 = static_cast<float>(placement.y + scaled_pixel(quad->y + quad->height - original_y));
        const int source_width = quad->source_width ? quad->source_width : quad->width;
        const int source_height = quad->source_height ? quad->source_height : quad->height;
        // keep filtering inside each icon's texel centers when resizing the packed atlas
        const float u0 = (static_cast<float>(quad->u) + 0.5f) / 256.f;
        const float v0 = (static_cast<float>(quad->v) + 0.5f) / 256.f;
        const float u1 = (static_cast<float>(quad->u + source_width) - 0.5f) / 256.f;
        const float v1 = (static_cast<float>(quad->v + source_height) - 0.5f) / 256.f;
        vertex(tessellator, x0, y1, 0, u0, v1);
        vertex(tessellator, x1, y1, 0, u1, v1);
        vertex(tessellator, x1, y0, 0, u1, v0);
        vertex(tessellator, x0, y0, 0, u0, v0);
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_Tessellator_drawMaterialTexture)(
        tessellator, reinterpret_cast<void *>(SEAM_UiNinePatchMaterial), texture);
}

int bottom_status_install() {
    return hook_manager_patch_call(SEAM_HudFood_drawQuadsCall, 0xEBF05981u, reinterpret_cast<u32>(bottom_status_draw));
}
