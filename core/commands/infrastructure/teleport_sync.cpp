#include "teleport_sync.h"
#include "../../game_views.h"
#include "../../network/protocol/native_packet_views.h"

namespace {
struct TeleportEntityView {
    u8 reserved00[0x25A];
    u8 on_ground;
    u8 reserved25b[0xC21];
    float head_yaw;
};
static_assert(offsetof(TeleportEntityView, on_ground) == 0x25A);
static_assert(offsetof(TeleportEntityView, head_yaw) == 0xE7C);
constexpr u8 TeleportMovementMode = 2;
}  // namespace

int command_player_broadcast_teleport(void *player, const float position[3]) {
    const auto *entity = static_cast<const EntityView *>(player);
    const auto *movement = static_cast<const TeleportEntityView *>(player);
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(player);
    void *sender =
        level ? *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset) : nullptr;
    if (!sender) {
        return 0;
    }

    // MCPE's command handlers broadcast this correction after moving the server entity
    NativeMovePlayerPacketView packet{};
    packet.vtable = SEAM_MovePlayerPacket_vtable;
    packet.priority = 2;
    packet.reliability = 1;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_Entity_getRuntimeID)(packet.runtime_id, player);
    cp(packet.position, position, sizeof(packet.position));
    cp(packet.rotation, entity->rotation, sizeof(packet.rotation));
    packet.head_yaw = movement->head_yaw;
    packet.mode = TeleportMovementMode;
    packet.on_ground = movement->on_ground;
    if (entity->riding) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_Entity_getRuntimeID)(packet.riding_runtime_id,
                                                                                   entity->riding);
    }
    auto send = reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(sender))[SEAM_LoopbackPacketSender_sendVtableOffset / sizeof(void *)]);
    send(sender, &packet);
    return 1;
}
