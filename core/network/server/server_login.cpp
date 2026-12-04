#include "network/protocol/native_packet_views.h"
#include "network/network_views.h"
#include "../../../diagnostics/network/server_trace.h"
#include "../../seams.h"
#include "server_login.h"
#include "../auth/login_request.h"
#include "../auth/identity.h"
#include "../auth/crypto.h"
#include "../peers/peer_encryption.h"
#include "../peers/peer_capabilities.h"
#include "../session/ip_host_service.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/network_debug.h"

constinit static NuMC3DS_Hook login_hook{};
constinit static NuMC3DS_Hook admission_hook{};
/* the native handler admits one pending encrypted login at a time (+0xa8) */
constinit static void *pending_handler{};
constinit static void *pending_login{};
constinit static void *pending_peer{};
constinit static u8 pending_key[32]{};
constinit static u32 pending_capabilities{};

void server_login_reset() {
    pending_handler = nullptr;
    pending_login = nullptr;
    pending_peer = nullptr;
    pending_capabilities = 0;
    zero(pending_key, sizeof(pending_key));
}

static void disconnect(void *handler, const void *identifier) {
    NativeGstdString message = {};
    u32 scratch = 0;
    reinterpret_cast<void (*)(void *, const char *, u32 *)>(SEAM_StrCtor)(&message, "disconnectionScreen.disconnected",
                                                                          &scratch);
    reinterpret_cast<void (*)(void *, const void *, const void *, int)>(
        SEAM_ServerNetworkHandler_disconnectClientWithReason)(handler, identifier, &message, 0);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&message);
}

static void on_admission(void *handler, int accepted) {
    void *login = static_cast<ServerNetworkHandlerView *>(handler)->pending_login;
    void *peer = nullptr;
    u8 identifier[32], key[32];
    u32 capabilities = 0;
    if (handler == pending_handler && login && login == pending_login) {
        peer = pending_peer;
        cp(identifier, login, sizeof(identifier));
        cp(key, pending_key, sizeof(key));
        capabilities = pending_capabilities;
        server_login_reset();
    }
    /* admission flushes 0x03 before destroying the pending packet, Enable encryption after that flush */
    reinterpret_cast<void (*)(void *, int)>(admission_hook.trampoline)(handler, accepted);
    if (accepted && peer && static_cast<ServerNetworkHandlerView *>(handler)->authenticated) {
        if (peer_encryption_enable(peer, key)) {
            peer_capabilities_set(peer, capabilities);
        } else {
            disconnect(handler, identifier);
        }
    }
    zero(key, sizeof(key));
}

static void on_login(void *handler, void *identifier, void *packet) {
    u32 scratch = 0;
    u8 secret[P384_SHARED_SECRET_BYTES];
    Sha256Context hash;
    NativeGstdString public_key = {};
    if (!ip_host_service_is_host()) {
        reinterpret_cast<void (*)(void *, void *, void *)>(login_hook.trampoline)(handler, identifier, packet);
        if (static_cast<ServerNetworkHandlerView *>(handler)->authenticated &&
            static_cast<ServerNetworkHandlerView *>(handler)->pending_login) {
            on_admission(handler, 1);
        }
        return;
    }
    LoginIdentity *login;
    if (static_cast<ServerNetworkHandlerView *>(handler)->pending_login ||
        !(login = static_cast<LoginIdentity *>(static_cast<NativeLoginPacketView *>(packet)->connection_request))) {
        reinterpret_cast<void (*)(void *, void *, void *)>(login_hook.trampoline)(handler, identifier, packet);
        return;
    }
    void *network;
    network = static_cast<ServerNetworkHandlerView *>(handler)->network;
    void *peer =
        reinterpret_cast<void *(*)(void *, void *)>(SEAM_NetworkHandler_getEncryptedPeerForUser)(network, identifier);
    reinterpret_cast<void (*)(void *, void *, void *)>(login_hook.trampoline)(handler, identifier, packet);
    void *pending = static_cast<ServerNetworkHandlerView *>(handler)->pending_login;
    if (!peer || !pending) {
        return;
    }
    Identity *identity;
    const char *salt;
    u32 salt_length;
    if (!identity_get(&identity) ||
        !native_string_view(&static_cast<PendingLoginView *>(pending)->salt, &salt, &salt_length) ||
        salt_length != 16u || !p384_shared_secret(identity->private_key, login->public_key, secret)) {
        on_admission(handler, 0);
        return;
    }
    sha256_init(&hash);
    sha256_update(&hash, salt, salt_length);
    sha256_update(&hash, secret, sizeof(secret));
    sha256_final(&hash, pending_key);
    zero(secret, sizeof(secret));
    reinterpret_cast<void (*)(void *, const char *, u32 *)>(SEAM_StrCtor)(&public_key, identity->public_key_pem,
                                                                          &scratch);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(
        reinterpret_cast<u8 *>(&static_cast<PendingLoginView *>(pending)->public_key), &public_key);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&public_key);
    pending_handler = handler;
    pending_login = pending;
    pending_peer = peer;
    pending_capabilities = login->capabilities;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_login_handshake_ready());
    on_admission(handler, 1);
}

int server_login_install() {
    server_login_reset();
    if (hook_install_pair(&login_hook, SEAM_ServerNetworkHandler_handleLoginPacket, on_login, 0xE92D4FF0u,
                          0xE1A04000u)) {
        return -119;
    }
    return hook_install_pair(&admission_hook, SEAM_ServerNetworkHandler_disconnectClient, on_admission, 0xE92D40F0u,
                             0xE1A04000u)
               ? -120
               : 0;
}
