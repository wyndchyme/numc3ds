#include "../mob_equipment_sync_service.h"
#include "entity/equipment_view.h"
#include "../../internal.h"

enum {
    EQUIPMENT_PACKET_ENTITY_ID_LOW = 0x8,
    EQUIPMENT_PACKET_ENTITY_ID_HIGH = 0xC,
};

using PacketFactoryFn = void (*)(void **, unsigned);
using EntityUniqueIdFn = const u32 *(*)(void *);
using ItemInstanceCopyAssignFn = void (*)(void *, const void *);
using PacketSendFn = void (*)(void *, void *);

enum {
    MOB_EQUIPMENT_PACKET_ID = 0x1f,
    MOB_EQUIPMENT_ITEM_OFFSET = 0x10,
    MOB_EQUIPMENT_SLOT_OFFSET = 0x40,
    MOB_EQUIPMENT_SELECTED_SLOT_OFFSET = 0x44,
    MOB_EQUIPMENT_FORCE_NULL_OFFSET = 0x48,
    MOB_EQUIPMENT_CONTAINER_OFFSET = 0x49,
    MOB_EQUIPMENT_WIRE_SLOT_OFFSET = 0x4a,
    MOB_EQUIPMENT_WIRE_SELECTED_SLOT_OFFSET = 0x4b,
    MOB_EQUIPMENT_WIRE_CONTAINER_OFFSET = 0x4c
};

int command_mob_sync_equipment(void *mob, const void *item, int slot, int selected_slot, unsigned container_id) {
    void *packet = nullptr;
    if (!mob || !item || slot < 0 || selected_slot < 0 || container_id > 0xffu) {
        return 0;
    }
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(mob);
    void *sender =
        level ? *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset) : nullptr;
    const u32 *unique_id = reinterpret_cast<EntityUniqueIdFn>(SEAM_Entity_getUniqueID)(mob);
    if (!sender || !unique_id) {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, MOB_EQUIPMENT_PACKET_ID);
    if (!packet) {
        return 0;
    }
    *reinterpret_cast<u32 *>(static_cast<u8 *>(packet) + EQUIPMENT_PACKET_ENTITY_ID_LOW) = unique_id[0];
    *reinterpret_cast<u32 *>(static_cast<u8 *>(packet) + EQUIPMENT_PACKET_ENTITY_ID_HIGH) = unique_id[1];
    reinterpret_cast<ItemInstanceCopyAssignFn>(SEAM_ItemInstance_copyAssign)(
        static_cast<u8 *>(packet) + MOB_EQUIPMENT_ITEM_OFFSET, item);
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + MOB_EQUIPMENT_SLOT_OFFSET) = slot;
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + MOB_EQUIPMENT_SELECTED_SLOT_OFFSET) = selected_slot;
    *(static_cast<u8 *>(packet) + MOB_EQUIPMENT_FORCE_NULL_OFFSET) = 0;
    *(static_cast<u8 *>(packet) + MOB_EQUIPMENT_CONTAINER_OFFSET) = static_cast<u8>(container_id);
    *(static_cast<u8 *>(packet) + MOB_EQUIPMENT_WIRE_SLOT_OFFSET) = static_cast<u8>(slot);
    *(static_cast<u8 *>(packet) + MOB_EQUIPMENT_WIRE_SELECTED_SLOT_OFFSET) = static_cast<u8>(selected_slot);
    *(static_cast<u8 *>(packet) + MOB_EQUIPMENT_WIRE_CONTAINER_OFFSET) = static_cast<u8>(container_id);
    reinterpret_cast<PacketSendFn>(SEAM_LoopbackSend)(sender, packet);
    reinterpret_cast<PacketDtor>(SEAM_MobEquipmentPacket_dtor)(packet);
    return 1;
}

int command_mob_sync_armor(void *mob) {
    if (!mob) {
        return 0;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_Mob_sendInventory)(mob);
    return 1;
}

/* MCPE 1.1.5 Mob::clearEquipment counts each occupied equipment slot once */
int command_mob_clear_equipment(void *mob) {
    if (!mob) {
        return 0;
    }
    u32 empty[12];
    reinterpret_cast<void (*)(void *)>(SEAM_ItemInstance_defaultCtor)(empty);
    int removed = 0;
    for (int slot = 0; slot < 6; slot++) {
        void *item = slot < 4 ? reinterpret_cast<void *(*)(void *, int)>(SEAM_Mob_getArmorSlot)(mob, slot)
                              : (slot == 4 ? mob_mainhand_item(mob) : mob_offhand_item(mob));
        if (!reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_isNull)(item)) {
            reinterpret_cast<ItemInstanceCopyAssignFn>(SEAM_ItemInstance_copyAssign)(item, empty);
            removed++;
        }
    }
    reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(empty);
    return removed;
}
