#include "ui/framework/ui_types.h"
#include "../../resource_lifecycle.h"
#include "../../../diagnostics/messages.h"
#include "inventory_presentation.h"
#include "../components/ui_sprite.h"
#include "ui_seam_bridge.h"
#include "state.h"

using DrawItem = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, const void *, int, int, float, float);
using DrawDurability = void (*)(void *, const void *, int, int, int);
using DrawCount = void (*)(void *, const void *, int, int, u32);

void inventory_presentation_init(InventoryPresentation *presentation) {
    presentation->cursor = nullptr;
    presentation->resource_epoch = ~0u;
}

void inventory_presentation_destroy(InventoryPresentation *presentation) {
    ui_sprite_destroy(presentation->cursor);
    presentation->cursor = nullptr;
}

static void prepare_cursor(InventoryPresentation *presentation, void *screen) {
    if (!ui_resources_ready() || presentation->resource_epoch == resource_lifecycle_epoch()) {
        return;
    }
    inventory_presentation_destroy(presentation);
    presentation->resource_epoch = resource_lifecycle_epoch();
    presentation->cursor = ui_sprite_create_from_location(
        screen, "resourcepacks/vanilla/client/textures/numc3ds/inventory_cursor.png", 1, -9, -9, 18, 18, 0, 0, 32, 32);
    if (!presentation->cursor) {
        diagnostic_message(DIAGNOSTIC_INVENTORY_CURSOR_CREATION_FAILED);
    }
}

static void draw_cursor(void *sprite, float x, float y) {
    /* MatrixStack::Ref has two words, its destructor restores the matrix */
    u32 frame[2];
    (reinterpret_cast<void (*)(void *, void *)>(SEAM_MatrixStack_push))(
        frame, *reinterpret_cast<void **>(SEAM_MatrixStack_world));
    float *matrix = (reinterpret_cast<float *(*)(void *)>(SEAM_MatrixStack_top))(frame);
    for (u32 i = 0; i < 4; i++) {
        matrix[12 + i] += matrix[i] * x + matrix[4 + i] * y;
    }
    ui_sprite_draw(sprite);
    (reinterpret_cast<void (*)(void *)>(SEAM_MatrixStack_pop))(frame);
}

void inventory_presentation_draw(InventoryPresentation *presentation, void *screen, const InventoryStack *carried,
                                 float x, float y, int show_cursor) {
    u32 count = inventory_stack_count(carried);
    if (count) {
        void *renderer = (static_cast<UiContainerInventoryScreenView *>(screen))->item_renderer;
        void *player = (static_cast<UiContainerInventoryScreenView *>(screen))->player;
        int left = static_cast<int>(x) - 16;
        int top = static_cast<int>(y) - 16;
        (reinterpret_cast<DrawItem>(SEAM_ItemRenderer_renderGuiItem))(renderer, player, carried, left, top, 1.f, 2.f);
        (reinterpret_cast<DrawDurability>(SEAM_InventoryRenderer_renderDurability))(renderer, carried, left, top, 0);
        (reinterpret_cast<DrawCount>(SEAM_InventoryRenderer_renderCount))(renderer, carried, left, top, count);
    }
    if (show_cursor) {
        prepare_cursor(presentation, screen);
        if (presentation->cursor) {
            draw_cursor(presentation->cursor, x, y);
        }
    }
}
