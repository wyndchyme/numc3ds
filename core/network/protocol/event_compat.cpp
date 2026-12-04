#include "native_packet_views.h"
#include "event_compat.h"
#include "../peers/peer_capabilities.h"
#include "../../seams.h"

int event_compat_can_send(void *handler, void *identifier, u32 packet_id, const void *packet) {
    if (packet_id != PACKET_EVENT) {
        return 1;
    }
    /* protocol 113 defines event types 0..8, MC3DS extends this with agent
       creation (9) and the host pause notification (10) */
    u32 type = static_cast<const NativeEventPacketView *>(packet)->type;
    if (type <= 8) {
        return 1;
    }
    if (type == 10) {
        void *peer = reinterpret_cast<void *(*)(void *, void *)>(SEAM_NetworkHandler_getEncryptedPeerForUser)(
            handler, identifier);
        return peer_capabilities_has(peer, PEER_CAPABILITY_HOST_PAUSE);
    }
    return 0;
}
