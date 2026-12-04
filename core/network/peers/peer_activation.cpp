#include "network/network_views.h"
#include "peer_activation.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

using ConnectionConstructorFn = void *(*)(void *, void *, void *, u32, u32, u32, int, int);
using PeerToggleFn = void (*)(void *, int, int);

constinit static NuMC3DS_Hook connection_constructor_hook{};

static void activate_wrappers(void *connection) {
    if (!connection) {
        return;
    }
    void *compressed = static_cast<NetworkConnectionView *>(connection)->compressed_peer;
    void *batched = static_cast<NetworkConnectionView *>(connection)->batched_peer;
    if (!compressed || !batched) {
        return;
    }
    reinterpret_cast<PeerToggleFn>(SEAM_CompressedNetworkPeer_setCompression)(compressed, 1, 1);
    reinterpret_cast<PeerToggleFn>(SEAM_BatchedNetworkPeer_setBatching)(batched, 1, 1);
}

static void *on_connection_constructor(void *connection, void *identifier, void *peer, u32 reliability, u32 address_low,
                                       u32 address_high, int direct_peer, int observer) {
    ConnectionConstructorFn original =
        reinterpret_cast<ConnectionConstructorFn>(connection_constructor_hook.trampoline);
    void *result =
        original(connection, identifier, peer, reliability, address_low, address_high, direct_peer, observer);
    activate_wrappers(result);
    return result;
}

int peer_activation_install() {
    zero(&connection_constructor_hook, sizeof(connection_constructor_hook));
    connection_constructor_hook.target = SEAM_NetworkHandler_Connection_constructor;
    connection_constructor_hook.replacement = reinterpret_cast<u32>(on_connection_constructor);
    connection_constructor_hook.expected[0] = 0xE92D47F0u;
    connection_constructor_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&connection_constructor_hook)) {
        return -64;
    }
    return 0;
}
