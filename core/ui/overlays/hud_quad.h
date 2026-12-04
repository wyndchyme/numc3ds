#ifndef NUMC3DS_HUD_QUAD_H
#define NUMC3DS_HUD_QUAD_H

#include "rt.h"

struct HudQuad {
    int x;
    int y;
    int u;
    int v;
    int width;
    int height;
    int source_width;
    int source_height;
};

struct HudQuadVector {
    HudQuad *begin;
    HudQuad *end;
    HudQuad *capacity;
};

static_assert(sizeof(HudQuad) == 0x20);

#endif
