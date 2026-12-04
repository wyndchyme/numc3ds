#ifndef NUMC3DS_UI_FORM_STYLE_H
#define NUMC3DS_UI_FORM_STYLE_H
#include "ui_form_screen.h"
#include "ui_widgets.h"
extern const Color ui_form_background, ui_form_white;
void ui_form_pack_colors_reload();
void ui_form_field(void *screen, int x, int y, int width, int height, int editable);
void ui_form_field_styled(void *screen, int x, int y, int width, int height, int editable, const UiFormStyle *style);
struct UiFormHeader {
    void *layer;
};
void ui_form_header(void *screen, int width, UiCachedText *title, UiFormHeader *header);
void ui_form_header_styled(void *screen, int width, UiCachedText *title, UiFormHeader *header,
                           const UiFormStyle *style);
void ui_form_header_reset(UiFormHeader *header);
#endif
