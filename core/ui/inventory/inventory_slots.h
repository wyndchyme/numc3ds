#ifndef NUMC3DS_INVENTORY_SLOTS_H
#define NUMC3DS_INVENTORY_SLOTS_H
#include <3ds/types.h>

#include "inventory_stack.h"
#include "ui_types.h"

enum {
    INVENTORY_NO_SLOT = -1,
    INVENTORY_FIRST_PLAYER_SLOT = 9,
    INVENTORY_LAST_HOTBAR_SLOT = 17,
    INVENTORY_LAST_PLAYER_SLOT = 44,
};

void inventory_slots_read(void *screen, int id, InventoryStack *result);
int inventory_slots_can_take(void *screen, int id);
int inventory_slots_can_place(void *screen, int id, const InventoryStack *stack);
u32 inventory_slots_capacity(void *screen, int id, const InventoryStack *stack, const InventoryStack *occupant);
void inventory_slots_write(void *screen, int id, const InventoryStack *stack);
UiButtonView *inventory_slots_hit(void *screen, int x, int y);
void inventory_slots_focus(void *screen, UiButtonView *previous, UiButtonView *button);
// applies the cursor destination when the native selection override calls its base
bool inventory_slots_apply_requested_focus(void *screen);
int inventory_slots_updating_focus();
UiButtonView *inventory_slots_focused(void *screen);
int inventory_slots_is_catalogue(void *screen, int id);
int inventory_slots_install();

#endif
