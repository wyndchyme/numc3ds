#ifndef NUMC3DS_UI_PUBLIC_NINE_PATCH_H
#define NUMC3DS_UI_PUBLIC_NINE_PATCH_H

#include "numc3ds_ui_framework.h"

void *ui_public_nine_patch_create(void *screen, const char *resource, int resource_type, NuMC3DS_UiRect source,
                                  int border_x, int border_y, int width, int height);
void ui_public_nine_patch_draw(void *layer, NuMC3DS_UiRect bounds);

#endif
