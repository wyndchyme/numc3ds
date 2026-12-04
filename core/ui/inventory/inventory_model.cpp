#include "inventory_model.h"

static u32 smaller(u32 a, u32 b) {
    return a < b ? a : b;
}

static u32 carried_room(const InventoryModel *model, const InventoryStack *source) {
    u32 count = inventory_stack_count(&model->carried);
    if (count && !inventory_stack_compatible(&model->carried, source)) {
        return 0;
    }
    u32 limit = inventory_stack_limit(count ? &model->carried : source);
    return count < limit ? limit - count : 0;
}

static void copy_count(InventoryStack *result, const InventoryStack *source, u32 count) {
    inventory_stack_init(result);
    inventory_stack_assign(result, source);
    inventory_stack_set_count(result, count);
}

void inventory_model_init(InventoryModel *model, const InventoryAccess *access, void *context) {
    inventory_stack_init(&model->carried);
    model->access = access;
    model->context = context;
}

void inventory_model_destroy(InventoryModel *model) {
    inventory_stack_destroy(&model->carried);
}

static u32 take_from(InventoryModel *model, InventorySlot slot, u32 requested, const InventoryStack *source) {
    const InventoryAccess *access = model->access;
    u32 available = inventory_stack_count(source);
    u32 room = available ? carried_room(model, source) : 0;
    u32 amount = smaller(requested, smaller(available, room));
    u32 flags = access->flags(model->context, slot);
    if (flags & INVENTORY_SLOT_WHOLE_RESULT) {
        amount = available <= room && requested ? available : 0;
    }
    if (!amount || !access->can_take(model->context, slot, amount)) {
        return 0;
    }

    InventoryStack remainder;
    copy_count(&remainder, source, available - amount);
    int accepted = (flags & INVENTORY_SLOT_CATALOGUE) || access->replace(model->context, slot, source, &remainder);
    if (accepted) {
        u32 previous = inventory_stack_count(&model->carried);
        if (!previous) {
            inventory_stack_assign(&model->carried, source);
        }
        inventory_stack_set_count(&model->carried, previous + amount);
    }
    inventory_stack_destroy(&remainder);
    return accepted ? amount : 0;
}

u32 inventory_model_take(InventoryModel *model, InventorySlot slot, u32 requested) {
    InventoryStack source;
    model->access->read(model->context, slot, &source);
    u32 amount = take_from(model, slot, requested, &source);
    inventory_stack_destroy(&source);
    return amount;
}

u32 inventory_model_place(InventoryModel *model, InventorySlot slot, u32 requested) {
    u32 carried = inventory_stack_count(&model->carried);
    const InventoryAccess *access = model->access;
    if (!carried || !requested || !access->can_place(model->context, slot, &model->carried)) {
        return 0;
    }

    InventoryStack occupant;
    access->read(model->context, slot, &occupant);
    u32 occupied = inventory_stack_count(&occupant);
    u32 limit =
        smaller(access->limit(model->context, slot, &model->carried), inventory_stack_limit(&model->carried));
    u32 room = occupied < limit ? limit - occupied : 0;
    if (occupied && !inventory_stack_compatible(&occupant, &model->carried)) {
        room = 0;
    }
    u32 amount = smaller(requested, smaller(carried, room));
    if (!amount) {
        inventory_stack_destroy(&occupant);
        return 0;
    }

    InventoryStack placed;
    copy_count(&placed, occupied ? &occupant : &model->carried, occupied + amount);
    int accepted = access->replace(model->context, slot, &occupant, &placed);
    if (accepted) {
        inventory_stack_set_count(&model->carried, carried - amount);
    }
    inventory_stack_destroy(&placed);
    inventory_stack_destroy(&occupant);
    return accepted ? amount : 0;
}

int inventory_model_swap(InventoryModel *model, InventorySlot slot) {
    const InventoryAccess *access = model->access;
    u32 carried = inventory_stack_count(&model->carried);
    if (!carried || !access->can_place(model->context, slot, &model->carried) ||
        access->limit(model->context, slot, &model->carried) < carried) {
        return 0;
    }
    if (access->flags(model->context, slot) != INVENTORY_SLOT_FINITE) {
        return 0;
    }

    InventoryStack occupant;
    access->read(model->context, slot, &occupant);
    u32 count = inventory_stack_count(&occupant);
    int accepted = count && !inventory_stack_compatible(&occupant, &model->carried) &&
                   access->can_take(model->context, slot, count) &&
                   access->replace(model->context, slot, &occupant, &model->carried);
    if (accepted) {
        inventory_stack_assign(&model->carried, &occupant);
    }
    inventory_stack_destroy(&occupant);
    return accepted;
}

u32 inventory_model_move(InventoryModel *model, InventorySlot source, InventorySlot destination,
                              u32 requested) {
    const InventoryAccess *access = model->access;
    if (!requested || (source.collection == destination.collection && source.index == destination.index)) {
        return 0;
    }
    if (access->flags(model->context, source) != INVENTORY_SLOT_FINITE ||
        access->flags(model->context, destination) != INVENTORY_SLOT_FINITE) {
        return 0;
    }

    InventoryStack from;
    access->read(model->context, source, &from);
    u32 available = inventory_stack_count(&from);
    if (!available || !access->can_place(model->context, destination, &from)) {
        inventory_stack_destroy(&from);
        return 0;
    }
    InventoryStack to;
    access->read(model->context, destination, &to);
    u32 occupied = inventory_stack_count(&to);
    u32 limit = smaller(access->limit(model->context, destination, &from), inventory_stack_limit(&from));
    u32 room = occupied < limit ? limit - occupied : 0;
    if (occupied && !inventory_stack_compatible(&from, &to)) {
        room = 0;
    }
    u32 amount = smaller(requested, smaller(available, room));
    int accepted = amount && access->can_take(model->context, source, amount) &&
                   access->move(model->context, source, destination, &from, &to, amount);
    inventory_stack_destroy(&to);
    inventory_stack_destroy(&from);
    return accepted ? amount : 0;
}

int inventory_model_activate(InventoryModel *model, InventorySlot slot, int secondary) {
    if (model->access->flags(model->context, slot) & INVENTORY_SLOT_CATALOGUE) {
        if (inventory_stack_count(&model->carried)) {
            inventory_stack_set_count(&model->carried, 0);
            return 1;
        }
        InventoryStack item;
        model->access->read(model->context, slot, &item);
        u32 count = inventory_stack_count(&item);
        if (count) {
            inventory_stack_set_count(&item, secondary ? 1 : inventory_stack_limit(&item));
            inventory_stack_assign(&model->carried, &item);
        }
        inventory_stack_destroy(&item);
        return count != 0;
    }
    u32 carried = inventory_stack_count(&model->carried);
    if (carried) {
        if (!model->access->can_place(model->context, slot, &model->carried)) {
            return inventory_model_take(model, slot, inventory_stack_limit(&model->carried)) != 0;
        }
        if (inventory_model_place(model, slot, secondary ? 1 : carried)) {
            return 1;
        }
        if (secondary) {
            return 0;
        }
        return inventory_model_swap(model, slot);
    }

    InventoryStack source;
    model->access->read(model->context, slot, &source);
    u32 count = inventory_stack_count(&source);
    u32 taken = take_from(model, slot, secondary ? (count + 1) / 2 : count, &source);
    inventory_stack_destroy(&source);
    return taken != 0;
}

static u32 coalesce_collection(InventoryModel *model, const InventorySlot *slots, u32 first, u32 end,
                                    int full) {
    u32 collected = 0;
    for (u32 cursor = end; cursor != first;) {
        InventorySlot slot = slots[--cursor];
        if (model->access->flags(model->context, slot) & INVENTORY_SLOT_CATALOGUE) {
            continue;
        }
        InventoryStack source;
        model->access->read(model->context, slot, &source);
        u32 count = inventory_stack_count(&source);
        u32 limit = count ? inventory_stack_limit(&source) : 0;
        int matches =
            count && (full ? count == limit : count < limit) && inventory_stack_compatible(&source, &model->carried);
        if (matches) {
            collected += take_from(model, slot, count, &source);
        }
        inventory_stack_destroy(&source);
        u32 carried = inventory_stack_count(&model->carried);
        if (carried >= inventory_stack_limit(&model->carried)) {
            break;
        }
    }
    return collected;
}

u32 inventory_model_coalesce(InventoryModel *model, const InventorySlot *slots, u32 count) {
    if (!inventory_stack_count(&model->carried)) {
        return 0;
    }
    u32 collected = 0;
    for (int full = 0; full != 2; full++) {
        for (u32 first = 0; first != count;) {
            u32 end = first + 1;
            while (end != count && slots[end].collection == slots[first].collection) {
                ++end;
            }
            collected += coalesce_collection(model, slots, first, end, full);
            if (inventory_stack_count(&model->carried) >= inventory_stack_limit(&model->carried)) {
                return collected;
            }
            first = end;
        }
    }
    return collected;
}
