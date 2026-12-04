#ifndef NUMC3DS_UI_REMAP_BUTTON_H
#define NUMC3DS_UI_REMAP_BUTTON_H
void *ui_remap_button_create(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                             int mask);
void ui_remap_button_set(void *button, int glyph, const char *name);
#endif
