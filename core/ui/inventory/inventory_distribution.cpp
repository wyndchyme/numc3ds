#include "inventory_distribution.h"

static int same_slot(InventorySlot a, InventorySlot b) {
    return a.collection == b.collection && a.index == b.index;
}

void inventory_distribution_begin(InventoryDistribution *distribution, InventoryModel *model,
                                  InventoryDistributionSlot *storage, u32 capacity, int one_per_slot) {
    distribution->model = model;
    distribution->slots = storage;
    distribution->count = 0;
    distribution->capacity = capacity;
    distribution->carried_quantity = inventory_stack_count(&model->carried);
    distribution->one_per_slot = one_per_slot;
    inventory_stack_init(&distribution->item);
    inventory_stack_assign(&distribution->item, &model->carried);
}

void inventory_distribution_end(InventoryDistribution *distribution) {
    inventory_stack_destroy(&distribution->item);
    distribution->count = 0;
}

static int accepts(const InventoryDistribution *distribution, InventorySlot slot) {
    InventoryModel *model = distribution->model;
    const InventoryAccess *access = model->access;
    if (access->flags(model->context, slot) != INVENTORY_SLOT_FINITE ||
        !access->can_place(model->context, slot, &distribution->item)) {
        return 0;
    }
    InventoryStack current;
    access->read(model->context, slot, &current);
    u32 count = inventory_stack_count(&current);
    u32 limit = access->limit(model->context, slot, &distribution->item);
    int accepted = count < limit && (!count || inventory_stack_compatible(&current, &distribution->item));
    inventory_stack_destroy(&current);
    return accepted;
}

static u32 reconcile(InventoryDistribution *distribution) {
    InventoryModel *model = distribution->model;
    u32 carried = inventory_stack_count(&model->carried);
    if (distribution->carried_quantity > carried) {
        distribution->carried_quantity = carried;
    }
    u32 total = distribution->carried_quantity;
    u32 kept = 0;
    for (u32 i = 0; i < distribution->count; i++) {
        InventoryDistributionSlot entry = distribution->slots[i];
        InventoryStack current;
        model->access->read(model->context, entry.slot, &current);
        u32 count = inventory_stack_count(&current);
        int compatible = !count || inventory_stack_compatible(&current, &distribution->item);
        inventory_stack_destroy(&current);
        if (!compatible) {
            continue;
        }
        if (entry.placed > count) {
            entry.placed = count;
        }
        distribution->slots[kept++] = entry;
        total += entry.placed;
    }
    distribution->count = kept;
    return total;
}

static InventoryDistributionSlot *find_donor(InventoryDistribution *distribution, u32 share) {
    for (u32 i = 0; i < distribution->count; i++) {
        if (distribution->slots[i].placed > share) {
            return &distribution->slots[i];
        }
    }
    return nullptr;
}

static void fill_slot(InventoryDistribution *distribution, InventoryDistributionSlot *receiver, u32 share) {
    InventoryModel *model = distribution->model;
    while (receiver->placed < share) {
        u32 needed = share - receiver->placed;
        InventoryDistributionSlot *donor = find_donor(distribution, share);
        u32 moved;
        if (donor) {
            u32 excess = donor->placed - share;
            moved = inventory_model_move(model, donor->slot, receiver->slot, needed < excess ? needed : excess);
            donor->placed -= moved;
        } else {
            moved = inventory_model_place(model, receiver->slot, needed);
        }
        if (!moved) {
            break;
        }
        receiver->placed += moved;
    }
}

static void redistribute(InventoryDistribution *distribution, u32 share, u32 unrelated_carried) {
    for (u32 i = 0; i < distribution->count; i++) {
        fill_slot(distribution, &distribution->slots[i], share);
    }
    for (u32 i = 0; i < distribution->count; i++) {
        InventoryDistributionSlot *entry = &distribution->slots[i];
        if (entry->placed > share) {
            entry->placed -= inventory_model_take(distribution->model, entry->slot, entry->placed - share);
        }
    }
    if (!distribution->slots[distribution->count - 1].placed) {
        --distribution->count;
    }
    u32 carried = inventory_stack_count(&distribution->model->carried);
    distribution->carried_quantity = carried > unrelated_carried ? carried - unrelated_carried : 0;
}

int inventory_distribution_visit(InventoryDistribution *distribution, InventorySlot slot) {
    for (u32 i = 0; i < distribution->count; i++) {
        if (same_slot(distribution->slots[i].slot, slot)) {
            return 0;
        }
    }
    const InventoryStack *carried = &distribution->model->carried;
    if (inventory_stack_count(carried) && !inventory_stack_compatible(carried, &distribution->item)) {
        return 0;
    }
    if (!inventory_stack_count(&distribution->item) || !accepts(distribution, slot)) {
        return 0;
    }
    if (distribution->one_per_slot) {
        if (distribution->count == distribution->capacity) {
            return 0;
        }
        u32 placed = inventory_model_place(distribution->model, slot, 1);
        if (!placed) {
            return 0;
        }
        distribution->slots[distribution->count++] = InventoryDistributionSlot{slot, placed};
        return 1;
    }

    /* Bedrock 1.26.52.3 0F92B2FC counts only this gesture's contributions
       existing slot contents and unrelated carried additions stay separate */
    u32 total = reconcile(distribution);
    if (!total || distribution->count == distribution->capacity) {
        return 0;
    }
    u32 share = total / (distribution->count + 1);
    if (!share) {
        share = 1;
    }
    if (total <= distribution->count * share) {
        return 0;
    }
    u32 carried_count = inventory_stack_count(carried);
    u32 unrelated = carried_count - distribution->carried_quantity;
    distribution->slots[distribution->count++] = InventoryDistributionSlot{slot, 0};
    redistribute(distribution, share, unrelated);
    return 1;
}
