#include "intellisense_item_renderer.h"
#include "internal.h"

using ItemRendererGetInstanceFn = void *(*)();
using ItemRendererRenderGuiItemFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, int, int, float, float,
                                                                              float, float, float);

void intellisense_item_renderer_draw(const void *item_instance, float x, float y, float scale) {
    if (!item_instance) {
        return;
    }
    void *renderer = (reinterpret_cast<ItemRendererGetInstanceFn>(SEAM_ItemRenderer_getInstance))();
    if (renderer) {
        (reinterpret_cast<ItemRendererRenderGuiItemFn>(SEAM_ItemRenderer_renderGuiItemNew))(
            renderer, const_cast<void *>(item_instance), 0, 0, x - 9.0f, y - 4.0f, 1.0f, 1.0f, scale);
    }
}
