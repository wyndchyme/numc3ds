#include "entity/container_vtable.h"
#include "../player_inventory_proxy_service.h"
#include "../../internal.h"

using GetInventoryFn = void *(*)(void *);
using ContainerSizeFn = int (*)(void *);
using ContainerSetItemFn = void (*)(void *, int, const void *);

void *command_player_inventory_proxy_inventory(void *proxy) {
    return proxy ? reinterpret_cast<GetInventoryFn>(SEAM_PlayerInventoryProxy_getInventory)(proxy) : nullptr;
}

int command_player_inventory_proxy_set_item(void *proxy, int slot, const void *item) {
    if (!proxy || !item || slot < 0) {
        return 0;
    }
    void *inventory = command_player_inventory_proxy_inventory(proxy);
    void **vtable = inventory ? *static_cast<void ***>(inventory) : nullptr;
    if (!vtable || !vtable[CONTAINER_VTBL_SIZE] || !vtable[CONTAINER_VTBL_SET_ITEM]) {
        return 0;
    }
    int size = reinterpret_cast<ContainerSizeFn>(vtable[CONTAINER_VTBL_SIZE])(inventory);
    if (slot >= size) {
        return 0;
    }
    reinterpret_cast<ContainerSetItemFn>(vtable[CONTAINER_VTBL_SET_ITEM])(inventory, slot, item);
    return 1;
}
