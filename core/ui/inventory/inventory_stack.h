#ifndef NUMC3DS_INVENTORY_STACK_H
#define NUMC3DS_INVENTORY_STACK_H
#include <3ds/types.h>

#include "rt.h"

/* holds its own native ItemInstance copy, including the tag and adventure-mode vectors */
struct InventoryStack {
    u32 words[12];
};

void inventory_stack_init(InventoryStack *stack);
void inventory_stack_destroy(InventoryStack *stack);
void inventory_stack_assign(InventoryStack *stack, const InventoryStack *other);
void inventory_stack_set_count(InventoryStack *stack, u32 count);
u32 inventory_stack_count(const InventoryStack *stack);
u32 inventory_stack_limit(const InventoryStack *stack);
int inventory_stack_compatible(const InventoryStack *a, const InventoryStack *b);

#endif
