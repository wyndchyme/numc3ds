#ifndef NUMC3DS_UI_DROPDOWN_H
#define NUMC3DS_UI_DROPDOWN_H
#include "ui_widgets.h"
struct UiDropdownListener {
    void **vtable;
};
struct UiDropdownOptions {
    const char *const *keys;
    unsigned count;
    UiDropdownListener *listener;
};
int ui_dropdown_create(void *screen, int id, int x, int y, int width, int height, const UiDropdownOptions *options,
                       UiShared *out);
int ui_dropdown_value(void *control);
void ui_dropdown_set_value(void *control, int value);
int ui_dropdown_opened(void *control);
void ui_dropdown_close(void *control);
void ui_dropdown_input(void *screen, void *control, int binding);
void ui_dropdown_move(void *control, int direction);
void ui_dropdown_draw_popup(void *screen, void *control, int x, int y);
#endif
