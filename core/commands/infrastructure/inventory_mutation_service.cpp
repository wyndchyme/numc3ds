#include "entity/player_vtable.h"
#include "entity/container_vtable.h"
#include "../inventory_mutation_service.h"
#include "../entity_classification.h"
#include "../mob_equipment_sync_service.h"
#include "../../internal.h"

using ContainerSizeFn = int (*)(void *);
using ContainerGetItemFn = void *(*)(void *, int);
using ContainerSetItemFn = void (*)(void *, int, const void *);
using ItemInstanceIsNullFn = int (*)(const void *);
using InventoryItemIdFn = int (*)(const void *);
using ProxyGetInventoryFn = void *(*)(void *);

static void *player_container(void *player) {
    if (!command_entity_is_player(player)) {
        return nullptr;
    }
    void *proxy = supplies(player);
    return proxy ? reinterpret_cast<ProxyGetInventoryFn>(SEAM_PlayerInventoryProxy_getInventory)(proxy) : nullptr;
}

static int item_matches(const void *item, const void *requested) {
    if (!item || reinterpret_cast<ItemInstanceIsNullFn>(SEAM_ItemInstance_isNull)(item)) {
        return 0;
    }
    if (!requested) {
        return 1;
    }
    if (reinterpret_cast<InventoryItemIdFn>(SEAM_ItemInstance_getId)(item) !=
        reinterpret_cast<InventoryItemIdFn>(SEAM_ItemInstance_getId)(requested)) {
        return 0;
    }
    return *reinterpret_cast<const unsigned short *>(static_cast<const u8 *>(requested) + 2) == 0x7fffu ||
           *reinterpret_cast<const unsigned short *>(static_cast<const u8 *>(item) + 2) ==
               *reinterpret_cast<const unsigned short *>(static_cast<const u8 *>(requested) + 2);
}

static int clear_slots(void *container, const void *requested, int maximum) {
    void **vtable = *static_cast<void ***>(container);
    if (!vtable || !vtable[CONTAINER_VTBL_SIZE] || !vtable[CONTAINER_VTBL_ITEM] || !vtable[CONTAINER_VTBL_SET_ITEM]) {
        return -1;
    }
    int size = reinterpret_cast<ContainerSizeFn>(vtable[CONTAINER_VTBL_SIZE])(container);
    int first = reinterpret_cast<ContainerSizeFn>(SEAM_FillingContainer_getLinkedSlotsCount)(container);
    if (first < 0 || first > size) {
        return -1;
    }
    u32 empty[12];
    reinterpret_cast<void (*)(void *)>(SEAM_ItemInstance_defaultCtor)(empty);
    int removed = 0;
    /* hotbar slots alias physical inventory slots, Visit each physical stack once
       3DS screens write fixed inventory slots, so their hotbar links must survive
       clearing a stack, including when its last item is removed */
    for (int slot = first; slot < size; slot++) {
        void *item = reinterpret_cast<ContainerGetItemFn>(vtable[CONTAINER_VTBL_ITEM])(container, slot);
        if (!item_matches(item, requested)) {
            continue;
        }
        int count = *static_cast<const u8 *>(item);
        int take = maximum > 0 && maximum - removed < count ? maximum - removed : count;
        if (maximum != 0) {
            if (take == count) {
                reinterpret_cast<ContainerSetItemFn>(vtable[CONTAINER_VTBL_SET_ITEM])(container, slot, empty);
            } else {
                u32 remainder[12];
                reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_copyCtor)(remainder, item);
                *reinterpret_cast<u8 *>(remainder) -= take;
                reinterpret_cast<ContainerSetItemFn>(vtable[CONTAINER_VTBL_SET_ITEM])(container, slot, remainder);
                reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(remainder);
            }
        }
        removed += take;
        if (maximum > 0 && removed == maximum) {
            break;
        }
    }
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(empty);
    return removed;
}

static int clear_player(void *player, void *item, int data, int maximum) {
    void *container = player_container(player);
    if (!container) {
        return -1;
    }
    u32 requested[12];
    if (item) {
        reinterpret_cast<ItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor)(requested, item, 1,
                                                                                 data < 0 ? 0x7fff : data);
    }
    int removed = clear_slots(container, item ? requested : nullptr, item ? maximum : -1);
    if (item) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(requested);
    } else if (removed >= 0) {
        removed += command_mob_clear_equipment(player);
    }
    if (removed > 0 && (!item || maximum != 0)) {
        void **vtable = *static_cast<void ***>(player);
        if (vtable && vtable[PLAYER_VTBL_SEND_INVENTORY]) {
            reinterpret_cast<void (*)(void *)>(vtable[PLAYER_VTBL_SEND_INVENTORY])(player);
        }
    }
    return removed;
}

int command_inventory_clear_players(void **players, unsigned count, void *item, int data, int max_count,
                                    int *removed_total) {
    int total = 0;
    int any_player = 0;
    if (removed_total) {
        *removed_total = 0;
    }
    if (!players || !count) {
        return -1;
    }
    for (unsigned index = 0; index < count; index++) {
        if (!players[index]) {
            continue;
        }
        int removed = clear_player(players[index], item, data, max_count);
        if (removed >= 0) {
            any_player = 1;
            total += removed;
        }
    }
    if (!any_player) {
        return -1;
    }
    if (removed_total) {
        *removed_total = total;
    }
    return total;
}
