#include "host_pack_peer.h"
#include "../network/peers/peer_capabilities.h"
#include "../seams.h"

constinit static HostPackFormat current_format{};

HostPackFormat host_pack_peer_format() {
    return current_format;
}
HostPackFormat host_pack_peer_begin(void *network, void *identifier) {
    HostPackFormat previous = current_format;
    void *peer =
        reinterpret_cast<void *(*)(void *, void *)>(SEAM_NetworkHandler_getEncryptedPeerForUser)(network, identifier);
    current_format = peer_capabilities_has(peer, PEER_CAPABILITY_NATIVE_PACKS) ? HOST_PACK_NATIVE : HOST_PACK_MCPE;
    return previous;
}
void host_pack_peer_end(HostPackFormat previous) {
    current_format = previous;
}
