#ifndef NUMC3DS_RENDER_DISTANCE_UI_H
#define NUMC3DS_RENDER_DISTANCE_UI_H
#include "ui_types.h"
int render_distance_ui_build(void *screen, UiSharedVector *graphics);
void render_distance_ui_destroy(void *screen);
void render_distance_ui_update(void *screen);
int render_distance_ui_label(void *row, char *out, unsigned capacity);
#endif
