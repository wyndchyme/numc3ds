#include "ui_grid_button_input.h"
#include "ui_grid_button_render.h"
#include "ui_native_vtable.h"
#include "ui_types.h"

constinit static UiNativeVtable grid_button_vtable{};

static void on_mapped_button(void *object, void *game, int binding) {
    UiButtonView *button = static_cast<UiButtonView *>(object);
    if (!button || !button->element.active || !button->element.visible || !button->element.selected || !button->owner ||
        !game || binding < 0) {
        return;
    }
    void *screen = static_cast<u8 *>(button->owner) - SCREEN_BUTTON_OWNER_OFFSET;
    if ((reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getScreen))(game) != screen) {
        return;
    }
    if (binding != (static_cast<UiScreenView *>(screen))->confirm_binding) {
        return;
    }
    void **listener = *static_cast<void ***>(button->owner);
    (reinterpret_cast<void (*)(void *, void *)>(listener[2]))(button->owner, button);
}

int ui_grid_button_enable_input(void *button) {
    if (!button) {
        return 0;
    }
    if (!grid_button_vtable.entries) {
        if (!ui_native_vtable_clone(&grid_button_vtable, *static_cast<void **>(button), 0xAC, 16) ||
            !ui_native_vtable_patch(&grid_button_vtable, 0x3C / 4, reinterpret_cast<void *>(on_mapped_button),
                                    nullptr) ||
            !ui_grid_button_patch_render(&grid_button_vtable)) {
            ui_native_vtable_destroy(&grid_button_vtable);
            return 0;
        }
    }
    ui_native_vtable_apply(button, 0, &grid_button_vtable);
    return 1;
}
