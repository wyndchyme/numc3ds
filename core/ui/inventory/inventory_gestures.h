#ifndef NUMC3DS_INVENTORY_GESTURES_H
#define NUMC3DS_INVENTORY_GESTURES_H
#include <3ds/types.h>

#include "inventory_distribution.h"

enum {
    INVENTORY_GESTURE_IDLE,
    INVENTORY_GESTURE_PICKUP,
    INVENTORY_GESTURE_PLACEMENT,
    INVENTORY_GESTURE_FINISHED,
};

struct InventoryGestures {
    InventoryModel *model;
    InventoryDistribution distribution;
    InventoryDistributionSlot *storage;
    u32 capacity;
    InventorySlot origin;
    int stage, secondary;
};

void inventory_gestures_init(InventoryGestures *gestures, InventoryModel *model, InventoryDistributionSlot *storage,
                             u32 capacity);
void inventory_gestures_cancel(InventoryGestures *gestures);
int inventory_gestures_press(InventoryGestures *gestures, InventorySlot slot, int secondary);
void inventory_gestures_move(InventoryGestures *gestures, const InventorySlot *slot);

#endif
