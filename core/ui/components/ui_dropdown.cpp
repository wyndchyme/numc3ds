#include "../../seams.h"
#include "ui_dropdown.h"
#include "ui_runtime.h"
int ui_dropdown_create(void *screen, int id, int x, int y, int width, int height, const UiDropdownOptions *options,
                       UiShared *out) {
    if (!options || !options->keys || !options->count) {
        return 0;
    }
    void *memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        0xf4, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return 0;
    }
    void *control = (reinterpret_cast<void *(*)(void *, void *, int, int, int, int, int)>(SEAM_DropdownButton_ctor))(
        memory, ui_screen_game(screen), id, x, y, width, height);
    if (!control) {
        return 0;
    }
    (reinterpret_cast<void *(*)(void *, const char *const *, int, void *)>(SEAM_DropdownButton_buildChoices))(
        control, options->keys, options->count, options->listener);
    (static_cast<UiButtonView *>(control))->drop_shadow = 0;
    (static_cast<UiButtonView *>(control))->owner = ui_screen_button_owner(screen);
    ui_element_set_screen(control, 0x80);
    ui_element_set_visible(control, 1);
    if (!ui_shared_from_object(control, out)) {
        return 0;
    }
    ui_screen_add_button(screen, out);
    return 1;
}
int ui_dropdown_value(void *control) {
    return control ? (static_cast<UiDropdownView *>(control))->selected_index : 0;
}
void ui_dropdown_set_value(void *control, int value) {
    if (control) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_DropdownButton_setSelectedIndex))(control, value);
    }
}
int ui_dropdown_opened(void *control) {
    return control && (static_cast<UiDropdownView *>(control))->expanded;
}
void ui_dropdown_close(void *control) {
    if (ui_dropdown_opened(control)) {
        reinterpret_cast<void (*)(void *)>(SEAM_DropdownButton_closeAndNotify)(control);
    }
}
void ui_dropdown_input(void *screen, void *control, int binding) {
    if (control) {
        (reinterpret_cast<void (*)(void *, void *, int)>(SEAM_DropdownButton_handleMappedButton))(
            control, ui_screen_game(screen), binding);
    }
}
void ui_dropdown_move(void *control, int direction) {
    if (ui_dropdown_opened(control) && (direction == UI_NAV_UP || direction == UI_NAV_DOWN)) {
        reinterpret_cast<void (*)(void *, int)>(SEAM_DropdownButton_moveSelection)(control, direction);
    }
}
void ui_dropdown_draw_popup(void *screen, void *control, int x, int y) {
    if (ui_dropdown_opened(control)) {
        (reinterpret_cast<void (*)(void *, void *, int, int)>(SEAM_DropdownButton_renderExpanded))(
            control, ui_screen_game(screen), x, y);
    }
}
