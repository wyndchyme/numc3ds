#ifndef NUMC3DS_INVENTORY_NAVIGATION_H
#define NUMC3DS_INVENTORY_NAVIGATION_H

#include "inventory_focus.h"

struct CreativeInventoryMove {
    UiButtonView *button;
    bool handled;
    bool to_tabs;
};

CreativeInventoryMove inventory_navigation_creative(void *screen, const UiButtonView *anchor, int direction);
UiButtonView *inventory_navigation_above_tabs(void *screen, float x, float y);
int inventory_navigation_page(void *screen, const UiButtonView *anchor, int direction);
int inventory_navigation_install();

#endif
