#ifndef NUMC3DS_UI_TEXT_STYLE_H
#define NUMC3DS_UI_TEXT_STYLE_H

#include "ui_runtime.h"
#include "ui_pack_colors.h"

#define ui_reference_text_color (*ui_pack_color(UiPackColor::Body))

void ui_text_style_set_shadow(void *component, int enabled);
int ui_text_style_install_hooks();

#endif
