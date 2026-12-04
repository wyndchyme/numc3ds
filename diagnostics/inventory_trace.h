#ifndef NUMC3DS_INVENTORY_TRACE_H
#define NUMC3DS_INVENTORY_TRACE_H

#include "../core/ui/inventory/inventory_gestures.h"
#include "../core/ui/inventory/inventory_pointer.h"

enum InventoryTraceEvent {
    INVENTORY_TRACE_PRESS,
    INVENTORY_TRACE_COALESCE,
    INVENTORY_TRACE_ACTIVATED,
    INVENTORY_TRACE_CONTROLLER,
    INVENTORY_TRACE_RELEASE
};

void inventory_trace_input(InventoryTraceEvent event, unsigned elapsed, int detail, int hover,
                           const InventoryModel *model, const InventoryGestures *gestures,
                           const InventoryPointer *pointer);

#endif
