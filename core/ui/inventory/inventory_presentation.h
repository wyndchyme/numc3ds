#ifndef NUMC3DS_INVENTORY_PRESENTATION_H
#define NUMC3DS_INVENTORY_PRESENTATION_H
#include <3ds/types.h>

#include "inventory_stack.h"

struct InventoryPresentation {
    void *cursor;
    u32 resource_epoch;
};

void inventory_presentation_init(InventoryPresentation *presentation);
void inventory_presentation_destroy(InventoryPresentation *presentation);
void inventory_presentation_draw(InventoryPresentation *presentation, void *screen, const InventoryStack *carried,
                                 float x, float y, int show_cursor);

#endif
