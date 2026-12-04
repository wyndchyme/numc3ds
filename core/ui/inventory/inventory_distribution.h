#ifndef NUMC3DS_INVENTORY_DISTRIBUTION_H
#define NUMC3DS_INVENTORY_DISTRIBUTION_H
#include <3ds/types.h>

#include "inventory_model.h"

struct InventoryDistributionSlot {
    InventorySlot slot;
    u32 placed;
};

struct InventoryDistribution {
    InventoryModel *model;
    InventoryDistributionSlot *slots;
    u32 count, capacity;
    u32 carried_quantity;
    InventoryStack item;
    int one_per_slot;
};

/* storage belongs to the screen session and covers its registered slots */
void inventory_distribution_begin(InventoryDistribution *distribution, InventoryModel *model,
                                  InventoryDistributionSlot *storage, u32 capacity, int one_per_slot);
int inventory_distribution_visit(InventoryDistribution *distribution, InventorySlot slot);
/* Ending keeps committed placements, it releases the gesture's item snapshot */
void inventory_distribution_end(InventoryDistribution *distribution);

#endif
