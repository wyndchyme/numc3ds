#include "../../../diagnostics/network/peers_trace.h"
#include "handshake_activation.h"
#include "../network_views.h"
#include "../protocol/native_packet_views.h"
#include "peer_encryption.h"
#include "../auth/handshake_crypto.h"
#include "../auth/identity.h"
#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../rt.h"
#include "../../../diagnostics/network_debug.h"

using GetEncryptedPeerForUserFn = void *(*)(void *, void *);
using NetworkHandlerOnHandshakeFn = void (*)(void *, void *);
using NetworkHandlerSendFn = void (*)(void *, void *, void *);

constinit static NuMC3DS_Hook server_handshake_hook{};

static void handshake_failure(const char *message, u32 length) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_handshake_activation_rejected(message, length));
}

static void on_server_handshake(void *handler, void *identifier, void *packet) {
    u8 key[CRYPTO_AES256_KEY_BYTES];
    struct {
        u32 vtable;
        u8 reliability;
        u8 client_sub_id;
        u8 pad[6];
    } handshake_pkt;
    static const char invalid_packet[] = "NuMC3DS: invalid Bedrock handshake packet\n";
    static const char crypto_failed[] = "NuMC3DS: Bedrock handshake crypto rejected\n";

    const char *public_key;
    const char *salt;
    u32 public_key_length;
    u32 salt_length;
    if (!handler || !identifier || !packet ||
        !native_string_view(&static_cast<ServerHandshakePacketView *>(packet)->public_key, &public_key,
                            &public_key_length) ||
        !native_string_view(&static_cast<ServerHandshakePacketView *>(packet)->salt, &salt, &salt_length) ||
        public_key_length > 512u || salt_length != 16u) {
        handshake_failure(invalid_packet, sizeof(invalid_packet) - 1u);
        return;
    }
    void *network_handler = static_cast<ClientNetworkHandlerView *>(handler)->network;
    GetEncryptedPeerForUserFn get_peer =
        reinterpret_cast<GetEncryptedPeerForUserFn>(SEAM_NetworkHandler_getEncryptedPeerForUser);
    void *peer = get_peer(network_handler, identifier);
    Identity *identity;
    if (!peer || !identity_get(&identity) ||
        !handshake_derive_key(identity, public_key, public_key_length, reinterpret_cast<const u8 *>(salt), key) ||
        !peer_encryption_enable(peer, key)) {
        handshake_failure(crypto_failed, sizeof(crypto_failed) - 1u);
        return;
    }
    reinterpret_cast<NetworkHandlerOnHandshakeFn>(SEAM_NetworkHandler_onHandshake)(network_handler, identifier);
    static_cast<ClientNetworkHandlerView *>(handler)->ready = 1;
    zero(&handshake_pkt, sizeof(handshake_pkt));
    handshake_pkt.vtable = SEAM_ClientToServerHandshakePacket_vtable;
    handshake_pkt.reliability = 2;
    handshake_pkt.client_sub_id = 1;
    reinterpret_cast<NetworkHandlerSendFn>(SEAM_NetworkHandler_send)(network_handler, identifier, &handshake_pkt);
}

int handshake_activation_install() {
    zero(&server_handshake_hook, sizeof(server_handshake_hook));
    server_handshake_hook.target = SEAM_ClientNetworkHandler_handleServerToClientHandshakePacket;
    server_handshake_hook.replacement = reinterpret_cast<u32>(on_server_handshake);
    server_handshake_hook.expected[0] = 0xE92D4030u;
    server_handshake_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&server_handshake_hook)) {
        return -80;
    }
    return 0;
}
