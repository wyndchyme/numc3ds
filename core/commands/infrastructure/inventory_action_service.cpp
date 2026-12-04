#include "../inventory_action_service.h"
#include "../../internal.h"

enum {
    ACTION_PACKET_ENCHANTMENT_ID = 0x3C,
    ACTION_PACKET_ENCHANTMENT_LEVEL = 0x40,
};

using PacketFactoryFn = void (*)(void **, unsigned);
using ItemInstanceCopyAssignFn = void (*)(void *, const void *);
using TargetedPacketSendFn = void (*)(void *, const void *, const void *);
using NetworkIdentifierCopyFn = void (*)(void *, void *);

enum {
    INVENTORY_ACTION_PACKET_ID = 0x2f,
    INVENTORY_ACTION_PACKET_ACTION_OFFSET = 0x38,
    INVENTORY_ACTION_PACKET_ITEM_OFFSET = 0x08,
    NETWORK_IDENTIFIER_SIZE = 0x20
};

int command_inventory_action_give(void *level, void *player, const void *item_instance) {
    void *packet = nullptr;
    u8 network_identifier[NETWORK_IDENTIFIER_SIZE];
    if (!level || !player || !item_instance) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender) {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, INVENTORY_ACTION_PACKET_ID);
    if (!packet) {
        return 0;
    }
    reinterpret_cast<ItemInstanceCopyAssignFn>(SEAM_ItemInstance_copyAssign)(
        static_cast<u8 *>(packet) + INVENTORY_ACTION_PACKET_ITEM_OFFSET, item_instance);
    *static_cast<u8 *>(static_cast<u8 *>(packet) + INVENTORY_ACTION_PACKET_ACTION_OFFSET) = 0;
    reinterpret_cast<NetworkIdentifierCopyFn>(SEAM_NetworkIdentifier_copyFromEntity)(network_identifier, player);
    reinterpret_cast<TargetedPacketSendFn>(SEAM_LoopbackPacketSender_sendTo)(sender, network_identifier, packet);
    reinterpret_cast<PacketDtor>(SEAM_InventoryActionPacket_dtor)(packet);
    return 1;
}

int command_inventory_action_enchant(void *level, void *player, const void *item_instance, int enchantment_id,
                                     int enchantment_level) {
    void *packet = nullptr;
    u8 network_identifier[NETWORK_IDENTIFIER_SIZE];
    if (!level || !player || !item_instance) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender) {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, INVENTORY_ACTION_PACKET_ID);
    if (!packet) {
        return 0;
    }
    reinterpret_cast<ItemInstanceCopyAssignFn>(SEAM_ItemInstance_copyAssign)(
        static_cast<u8 *>(packet) + INVENTORY_ACTION_PACKET_ITEM_OFFSET, item_instance);
    *static_cast<u8 *>(static_cast<u8 *>(packet) + INVENTORY_ACTION_PACKET_ACTION_OFFSET) = 2;
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + ACTION_PACKET_ENCHANTMENT_ID) = enchantment_id;
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + ACTION_PACKET_ENCHANTMENT_LEVEL) = enchantment_level;
    reinterpret_cast<NetworkIdentifierCopyFn>(SEAM_NetworkIdentifier_copyFromEntity)(network_identifier, player);
    reinterpret_cast<TargetedPacketSendFn>(SEAM_LoopbackPacketSender_sendTo)(sender, network_identifier, packet);
    reinterpret_cast<PacketDtor>(SEAM_InventoryActionPacket_dtor)(packet);
    return 1;
}
