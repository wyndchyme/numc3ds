#ifndef NUMC3DS_INVENTORY_HINTS_H
#define NUMC3DS_INVENTORY_HINTS_H
#include <3ds/types.h>

#include "ui_types.h"

enum { INVENTORY_HINT_COUNT = 8 };

struct InventoryHints {
    u32 keys[INVENTORY_HINT_COUNT];
    int widths[INVENTORY_HINT_COUNT];
    u32 resource_epoch;
};

void inventory_hints_init(InventoryHints *hints);
void inventory_hints_destroy(InventoryHints *hints);
void inventory_hints_draw(InventoryHints *hints, void *screen, int carrying, int can_quick_move, bool clear_hotbar,
                          bool drop_target);

#endif
