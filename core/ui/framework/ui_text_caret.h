#ifndef NUMC3DS_UI_TEXT_CARET_H
#define NUMC3DS_UI_TEXT_CARET_H
#include "rt.h"

void ui_text_caret_draw(void *screen, int x, int y);
void ui_text_caret_draw_font(void *screen, void *font, int x, int y);
void ui_text_caret_draw_color(void *screen, int x, int y, const Color *color);
void ui_text_caret_draw_font_color(void *screen, void *font, int x, int y, const Color *color);

#endif
