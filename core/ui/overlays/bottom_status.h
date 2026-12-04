#ifndef NUMC3DS_BOTTOM_STATUS_H
#define NUMC3DS_BOTTOM_STATUS_H

#include "hud_quad.h"

int bottom_status_install();
void bottom_status_render(void *component, int edge, int y, bool align_right);
void bottom_status_draw(void *component, void *texture, const HudQuadVector *quads);

#endif
