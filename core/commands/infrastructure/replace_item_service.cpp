#include "entity/player_vtable.h"
#include "entity/container_vtable.h"
#include "item/item_instance_view.h"
#include "../replace_item_service.h"
#include "../item_components.h"
#include "../item_validation_service.h"
#include "../entity_classification.h"
#include "../mob_equipment_sync_service.h"
#include "../player_inventory_proxy_service.h"
#include "../../internal.h"

enum {
    BLOCK_ENTITY_TYPE = 0x4C,
};

using BlockEntityFn = void *(*)(void *, const int *);
using ContainerSetItemFn = void (*)(void *, int, const void *);
using ContainerSizeFn = int (*)(void *);
using ItemInstanceIsNullFn = int (*)(const void *);
using MobItemSlotFn = void (*)(void *, int, const void *);
using MobOffhandItemFn = void (*)(void *, const void *);
using FillingContainerLinkedSlotFn = int (*)(void *, int);
using FillingContainerLinkSlotFn = int (*)(void *, int, int);
using FillingContainerNextEmptySlotFn = int (*)(void *);
using ItemInstanceHorseArmorFn = int (*)(const void *);
using ItemInstanceArmorFn = int (*)(const void *);
using ItemInstanceArmorSlotFn = int (*)(const void *);

enum {
    ENTITY_TYPE_MOB = 0x0100,
    ENTITY_TYPE_HORSE_FAMILY = 0x205300,
    ENTITY_TYPE_HORSE = 0x205317,
    ENTITY_TYPE_DONKEY = 0x205318,
    ENTITY_TYPE_MULE = 0x205319,
    ENTITY_TYPE_BLOCK_CONTAINER_MAX = 0x19,
    ENTITY_CONTAINER_TYPE_MASK = 0x0220e106,
    BLOCK_ENTITY_CONTAINER_OFFSET = 0x60
};

static int equipment_slot(const char *name) {
    if (!name) {
        return -1;
    }
    if (streq(name, "slot.weapon.mainhand")) {
        return 0;
    }
    if (streq(name, "slot.weapon.offhand")) {
        return 1;
    }
    if (streq(name, "slot.armor.head")) {
        return 2;
    }
    if (streq(name, "slot.armor.chest")) {
        return 3;
    }
    if (streq(name, "slot.armor.legs")) {
        return 4;
    }
    if (streq(name, "slot.armor.feet")) {
        return 5;
    }
    if (streq(name, "slot.hotbar")) {
        return 6;
    }
    if (streq(name, "slot.inventory")) {
        return 7;
    }
    if (streq(name, "slot.enderchest")) {
        return 8;
    }
    if (streq(name, "slot.saddle")) {
        return 9;
    }
    if (streq(name, "slot.armor")) {
        return 10;
    }
    if (streq(name, "slot.chest")) {
        return 11;
    }
    if (streq(name, "slot.container")) {
        return 12;
    }
    return -1;
}

static int make_item(void *storage, const char *name, int amount, int data) {
    if (!storage || !name) {
        return 0;
    }
    void *item = item_from_arg(name);
    if (!item || amount < 1 || amount > 32767 || data < 0 || data > 32767) {
        return 0;
    }
    zero(storage, 192);
    reinterpret_cast<ItemCountAuxCtorFn>(SEAM_ItemInstance_itemCountAuxCtor)(storage, item, amount, data);
    if (command_item_validate_instance(storage) != COMMAND_ITEM_VALID) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(storage);
        return 0;
    }
    return 1;
}

static void destroy_item(void *storage) {
    if (storage) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(storage);
    }
}
static void notify_player_inventory_changed(void *player) {
    if (!player) {
        return;
    }
    void **vtable = *static_cast<void ***>(player);
    if (vtable && vtable[PLAYER_VTBL_SEND_INVENTORY]) {
        reinterpret_cast<void (*)(void *)>(vtable[PLAYER_VTBL_SEND_INVENTORY])(player);
    }
}

static int container_set(void *container, int slot, const void *item, int *maximum_slot) {
    if (maximum_slot) {
        *maximum_slot = -1;
    }
    if (!container || !item || slot < 0) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(container);
    if (!vtable || !vtable[CONTAINER_VTBL_SIZE] || !vtable[CONTAINER_VTBL_SET_ITEM]) {
        return 0;
    }
    int size = reinterpret_cast<ContainerSizeFn>(vtable[CONTAINER_VTBL_SIZE])(container);
    if (maximum_slot) {
        *maximum_slot = size - 1;
    }
    if (slot >= size) {
        return 0;
    }
    reinterpret_cast<ContainerSetItemFn>(vtable[CONTAINER_VTBL_SET_ITEM])(container, slot, item);
    return 1;
}

static void *entity_container_component(void *entity) {
    return entity ? *reinterpret_cast<void **>(static_cast<u8 *>(entity) + SEAM_Entity_containerComponentOffset)
                  : nullptr;
}
static void *component_container(void *component) {
    return component
               ? *reinterpret_cast<void **>(static_cast<u8 *>(component) + SEAM_ContainerComponent_containerOffset)
               : nullptr;
}

static int component_set_item(void *component, int slot, const void *item, int *maximum_slot) {
    if (!component || !item || reinterpret_cast<ItemInstanceIsNullFn>(SEAM_ItemInstance_isNull)(item)) {
        return 0;
    }
    return container_set(component_container(component), slot, item, maximum_slot);
}

static int is_container_block_entity(void *entity) {
    if (!entity) {
        return 0;
    }
    int type = *reinterpret_cast<int *>(static_cast<u8 *>(entity) + BLOCK_ENTITY_TYPE);
    return type >= 0 && type <= ENTITY_TYPE_BLOCK_CONTAINER_MAX &&
           ((static_cast<unsigned>(1u) << static_cast<unsigned>(type)) & ENTITY_CONTAINER_TYPE_MASK) != 0;
}

ReplaceItemResult replace_item_block(void *source, const int position[3], const char *slot_type, int slot_id,
                                     const char *item_name, int amount, int data, const NativeJsonValue *components,
                                     int *maximum_slot, NativeGstdString *component_error) {
    u32 item_storage[48];
    if (maximum_slot) {
        *maximum_slot = -1;
    }
    if (!source || !position || !slot_type || !item_name || !streq(slot_type, "slot.container")) {
        return REPLACE_ITEM_NO_CONTAINER;
    }
    if (slot_id < 0 || slot_id > 255) {
        return REPLACE_ITEM_BAD_SLOT;
    }
    if (!make_item(item_storage, item_name, amount, data)) {
        return REPLACE_ITEM_FAILED;
    }
    if (!command_item_components_apply(item_storage, components, component_error)) {
        destroy_item(item_storage);
        return REPLACE_ITEM_BAD_COMPONENTS;
    }
    void *block_entity = reinterpret_cast<BlockEntityFn>(SEAM_BlockSource_getBlockEntity)(source, position);
    if (!is_container_block_entity(block_entity)) {
        destroy_item(item_storage);
        return REPLACE_ITEM_NO_CONTAINER;
    }
    int ok = container_set(static_cast<u8 *>(block_entity) + BLOCK_ENTITY_CONTAINER_OFFSET, slot_id, item_storage,
                           maximum_slot);
    destroy_item(item_storage);
    return ok ? REPLACE_ITEM_OK : REPLACE_ITEM_BAD_SLOT;
}

static int replace_player_hotbar(void *entity, int slot_id, const void *item, int *maximum_slot) {
    if (maximum_slot) {
        *maximum_slot = 8;
    }
    if (!command_entity_is_player(entity) || slot_id < 0 || slot_id >= 9) {
        return 0;
    }
    void *proxy = supplies(entity);
    void *container = command_player_inventory_proxy_inventory(proxy);
    if (!container) {
        return 0;
    }
    int physical =
        reinterpret_cast<FillingContainerLinkedSlotFn>(SEAM_FillingContainer_getLinkedSlot)(container, slot_id);
    if (physical < 0) {
        physical = reinterpret_cast<FillingContainerNextEmptySlotFn>(SEAM_FillingContainer_getNextEmptySlot)(container);
        if (physical < 0 || !reinterpret_cast<FillingContainerLinkSlotFn>(SEAM_FillingContainer_linkSlot)(
                                container, slot_id, physical)) {
            return 0;
        }
    }
    if (!command_player_inventory_proxy_set_item(proxy, physical, item)) {
        return 0;
    }
    notify_player_inventory_changed(entity);
    return 1;
}

static int replace_player_inventory(void *entity, int slot_id, const void *item, int *maximum_slot) {
    if (maximum_slot) {
        *maximum_slot = 0x1a;
    }
    if (!command_entity_is_player(entity) || slot_id < 0 || slot_id >= 0x1b) {
        return 0;
    }
    void *proxy = supplies(entity);
    if (!command_player_inventory_proxy_set_item(proxy, slot_id + 0x12, item)) {
        return 0;
    }
    notify_player_inventory_changed(entity);
    return 1;
}
static int item_is_named(const void *item_storage, const char *name) {
    if (!item_storage || !name) {
        return 0;
    }
    void *item = item_from_arg(name);
    return item && static_cast<const ItemInstanceView *>(item_storage)->item == item;
}
static int item_fits_armor_slot(const void *item, int slot) {
    return slot == 2 || (reinterpret_cast<ItemInstanceArmorFn>(SEAM_ItemInstance_isArmor)(item) != 0 &&
                         reinterpret_cast<ItemInstanceArmorSlotFn>(SEAM_ItemInstance_getSlotForItem)(item) == slot - 2);
}

static int replace_component_slot(void *entity, int requested_slot, int target_slot, const void *item,
                                  int *maximum_slot) {
    void *component = entity_container_component(entity);
    void *container = component_container(component);
    if (maximum_slot) {
        *maximum_slot = -1;
    }
    if (!container || requested_slot < 0 || target_slot < 0) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(container);
    if (!vtable || !vtable[CONTAINER_VTBL_SIZE]) {
        return 0;
    }
    int size = reinterpret_cast<ContainerSizeFn>(vtable[CONTAINER_VTBL_SIZE])(container);
    if (maximum_slot) {
        *maximum_slot = size - 1;
    }
    if (requested_slot >= size || target_slot >= size) {
        return 0;
    }
    return component_set_item(component, target_slot, item, maximum_slot);
}

ReplaceItemResult replace_item_entity(void *entity, const char *slot_type, int slot_id, const char *item_name,
                                      int amount, int data, const NativeJsonValue *components, int *maximum_slot,
                                      NativeGstdString *component_error) {
    int slot = equipment_slot(slot_type);
    int ok = 0;
    u32 item_storage[48];
    if (maximum_slot) {
        *maximum_slot = -1;
    }
    if (slot_id < 0 || slot_id > 32767) {
        return REPLACE_ITEM_BAD_SLOT;
    }
    if (!entity || slot < 0 || amount < 1 || amount > 64 || !make_item(item_storage, item_name, amount, data)) {
        return REPLACE_ITEM_FAILED;
    }
    if (!command_item_components_apply(item_storage, components, component_error)) {
        destroy_item(item_storage);
        return REPLACE_ITEM_BAD_COMPONENTS;
    }
    if (slot == 0) {
        if (command_entity_is_player(entity)) {
            void *proxy = supplies(entity);
            int selected =
                proxy
                    ? *reinterpret_cast<int *>(static_cast<u8 *>(proxy) + SEAM_PlayerInventoryProxy_selectedSlot_offset)
                    : -1;
            ok = replace_player_hotbar(entity, selected, item_storage, maximum_slot);
        } else if (command_entity_is_mob(entity)) {
            reinterpret_cast<MobItemSlotFn>(SEAM_Mob_setItemSlot)(entity, 0, item_storage);
            ok = command_mob_sync_equipment(entity, item_storage, 0, 0, 0);
        }
    } else if (slot == 1) {
        if (command_entity_is_type(entity, ENTITY_TYPE_MOB) &&
            item_instance_allows_offhand(reinterpret_cast<const ItemInstanceView *>(item_storage))) {
            reinterpret_cast<MobOffhandItemFn>(SEAM_Mob_setOffhandItem)(entity, item_storage);
            ok = command_mob_sync_equipment(entity, item_storage, 1, 0, 0x77);
        }
    } else if (slot >= 2 && slot <= 5) {
        if (command_entity_is_mob(entity) && item_fits_armor_slot(item_storage, slot)) {
            reinterpret_cast<MobItemSlotFn>(SEAM_Mob_setItemSlot)(entity, slot, item_storage);
            ok = command_mob_sync_armor(entity);
        }
    } else if (slot == 6) {
        ok = replace_player_hotbar(entity, slot_id, item_storage, maximum_slot);
    } else if (slot == 7) {
        ok = replace_player_inventory(entity, slot_id, item_storage, maximum_slot);
    } else if (slot == 8) {
        if (command_entity_is_player(entity)) {
            void *container =
                *reinterpret_cast<void **>(static_cast<u8 *>(entity) + SEAM_Player_enderChestContainerOffset);
            ok = container_set(container, slot_id, item_storage, maximum_slot);
        }
    } else if (slot == 9) {
        if (command_entity_is_type(entity, ENTITY_TYPE_HORSE_FAMILY) && item_is_named(item_storage, "saddle")) {
            ok = replace_component_slot(entity, slot_id, 0, item_storage, maximum_slot);
        }
    } else if (slot == 10) {
        if (command_entity_is_type(entity, ENTITY_TYPE_HORSE) &&
            reinterpret_cast<ItemInstanceHorseArmorFn>(SEAM_ItemInstance_isHorseArmorItem)(item_storage)) {
            ok = replace_component_slot(entity, slot_id, 1, item_storage, maximum_slot);
        }
    } else if (slot == 11) {
        if (command_entity_is_type(entity, ENTITY_TYPE_DONKEY) || command_entity_is_type(entity, ENTITY_TYPE_MULE)) {
            ok = replace_component_slot(entity, slot_id, slot_id + 1, item_storage, maximum_slot);
        }
    } else if (slot == 12) {
        ok = replace_component_slot(entity, slot_id, slot_id, item_storage, maximum_slot);
    }
    destroy_item(item_storage);
    if (ok) {
        return REPLACE_ITEM_OK;
    } else {
        if (maximum_slot && *maximum_slot >= 0) {
            return REPLACE_ITEM_BAD_SLOT;
        } else {
            return REPLACE_ITEM_FAILED;
        }
    }
}
