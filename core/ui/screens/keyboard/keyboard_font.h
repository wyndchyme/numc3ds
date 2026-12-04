#ifndef NUMC3DS_KEYBOARD_FONT_H
#define NUMC3DS_KEYBOARD_FONT_H
#include "ui_widgets.h"
int keyboard_font_prepare(void *screen);
const int *keyboard_font_glyph(unsigned code, int *layer);
void *keyboard_font_texture(unsigned layer);
void *keyboard_font_material();
void keyboard_font_dimensions(unsigned layer, float *width, float *height);
int keyboard_font_needs_fallback(void *screen, const char *text);
int keyboard_font_width(void *screen, const char *text);
void keyboard_font_label_origin(void *screen, const char *text, int x, int y, int width, int height, int *text_x,
                                int *text_y);
void keyboard_font_draw(void *screen, const char *text, int x, int y, const Color *color);
void keyboard_font_draw_scaled(void *screen, const char *text, float x, float y, float scale, const Color *color);
void keyboard_font_reset();
#endif
