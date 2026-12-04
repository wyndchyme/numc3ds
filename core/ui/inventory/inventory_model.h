#ifndef NUMC3DS_INVENTORY_MODEL_H
#define NUMC3DS_INVENTORY_MODEL_H
#include <3ds/types.h>

#include "inventory_stack.h"
#include "../../../include/numc3ds_ui_framework.h"

enum {
    INVENTORY_SLOT_FINITE = 0,
    INVENTORY_SLOT_CATALOGUE = 1,
    INVENTORY_SLOT_WHOLE_RESULT = 2,
};

struct InventoryModel {
    InventoryStack carried;
    const InventoryAccess *access;
    void *context;
};

void inventory_model_init(InventoryModel *model, const InventoryAccess *access, void *context);
/* return or drop carried before destroying the model */
void inventory_model_destroy(InventoryModel *model);
u32 inventory_model_take(InventoryModel *model, InventorySlot slot, u32 requested);
u32 inventory_model_place(InventoryModel *model, InventorySlot slot, u32 requested);
int inventory_model_swap(InventoryModel *model, InventorySlot slot);
u32 inventory_model_move(InventoryModel *model, InventorySlot source, InventorySlot destination, u32 requested);
int inventory_model_activate(InventoryModel *model, InventorySlot slot, int secondary);
/* each collection is in native slot order, Bedrock scans it backwards,
   collecting partial stacks before full stacks */
u32 inventory_model_coalesce(InventoryModel *model, const InventorySlot *slots, u32 count);

#endif
