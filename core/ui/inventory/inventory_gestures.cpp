#include "inventory_gestures.h"

static int same_slot(InventorySlot a, InventorySlot b) {
    return a.collection == b.collection && a.index == b.index;
}

void inventory_gestures_init(InventoryGestures *gestures, InventoryModel *model, InventoryDistributionSlot *storage,
                             u32 capacity) {
    zero(gestures, sizeof(*gestures));
    gestures->model = model;
    gestures->storage = storage;
    gestures->capacity = capacity;
}

void inventory_gestures_cancel(InventoryGestures *gestures) {
    if (gestures->stage == INVENTORY_GESTURE_PLACEMENT) {
        inventory_distribution_end(&gestures->distribution);
    }
    gestures->stage = INVENTORY_GESTURE_IDLE;
}

static int begin_placement(InventoryGestures *gestures, InventorySlot slot, int secondary) {
    inventory_distribution_begin(&gestures->distribution, gestures->model, gestures->storage, gestures->capacity,
                                 secondary);
    if (inventory_distribution_visit(&gestures->distribution, slot)) {
        gestures->stage = INVENTORY_GESTURE_PLACEMENT;
        return 1;
    }
    inventory_distribution_end(&gestures->distribution);
    return 0;
}

int inventory_gestures_press(InventoryGestures *gestures, InventorySlot slot, int secondary) {
    inventory_gestures_cancel(gestures);
    gestures->origin = slot;
    gestures->secondary = secondary;
    InventoryModel *model = gestures->model;
    if (inventory_stack_count(&model->carried)) {
        if (begin_placement(gestures, slot, secondary)) {
            return 1;
        }
        gestures->stage = INVENTORY_GESTURE_FINISHED;
        return inventory_model_activate(model, slot, secondary);
    }
    int changed = inventory_model_activate(model, slot, secondary);
    if (!changed) {
        return 0;
    }
    gestures->stage = INVENTORY_GESTURE_PICKUP;
    return 1;
}

void inventory_gestures_move(InventoryGestures *gestures, const InventorySlot *slot) {
    if (!slot) {
        return;
    }
    if (gestures->stage == INVENTORY_GESTURE_PICKUP && !same_slot(*slot, gestures->origin)) {
        begin_placement(gestures, *slot, gestures->secondary);
    } else if (gestures->stage == INVENTORY_GESTURE_PLACEMENT) {
        inventory_distribution_visit(&gestures->distribution, *slot);
    }
}
