#include "player_packet_sender.h"
#include "../entity_classification.h"
#include "../../rt.h"
#include "../../seams.h"

int command_packet_send_to_player(void *player, const void *packet) {
    u32 identifier[8];
    if (!player || !packet || !command_entity_is_player(player)) {
        return 0;
    }
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(player);
    void *sender =
        level ? *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset) : nullptr;
    if (!sender) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, void *)>(SEAM_NetworkIdentifier_copyFromEntity)(identifier, player);
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_LoopbackPacketSender_sendTo)(sender, identifier,
                                                                                                     packet);
    return 1;
}
