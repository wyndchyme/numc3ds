#include "ui_remap_button.h"
#include "ui_runtime.h"
#include "ui_native_vtable.h"
#include "ui_controller_tips.h"
#include "ui_seam_bridge.h"

struct RemapButton {
    UiButtonView native;
    int glyph;
    void *screen;
};
constinit static UiNativeVtable remap_vtable{};
static void (*native_label)(void *, int, int);

static void draw_label(void *object, int touch_x, int touch_y) {
    RemapButton *button = static_cast<RemapButton *>(object);
    UiElementView *element = &button->native.element;
    void *font = *reinterpret_cast<void **>(static_cast<u8 *>(button->native.game) + GAME_SMALL_FONT_OFFSET);
    if (!font) {
        return;
    }
    if (button->glyph < 0) {
        native_label(object, touch_x, touch_y);
        return;
    }
    ui_controller_glyph_render((static_cast<UiScreenView *>(button->screen))->render_context, button->glyph,
                               element->x + 5, element->y + (element->height - 16) / 2);
    native_label(object, touch_x, touch_y);
}

void *ui_remap_button_create(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                             int mask) {
    RemapButton *button = static_cast<RemapButton *>(
        ui_create_grid_button_extended(screen, id, x, y, width, height, label, visible, mask, sizeof(RemapButton)));
    if (!button) {
        return nullptr;
    }
    if (!remap_vtable.entries) {
        if (!ui_native_vtable_clone(&remap_vtable, button->native.element.vtable, 0xAC, 16) ||
            !ui_native_vtable_patch(&remap_vtable, 0xA4 / 4, reinterpret_cast<void *>(draw_label),
                                    reinterpret_cast<void **>(&native_label))) {
            ui_native_vtable_destroy(&remap_vtable);
            release_obj(button);
            return nullptr;
        }
    }
    button->native.drop_shadow = 0;
    button->glyph = -1;
    button->screen = screen;
    ui_native_vtable_apply(button, 0, &remap_vtable);
    return button;
}

void ui_remap_button_set(void *object, int glyph, const char *name) {
    if (!object) {
        return;
    }
    (static_cast<RemapButton *>(object))->glyph = glyph;
    ui_button_set_label(object, name);
}
