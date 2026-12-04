#include "network/network_views.h"
#include "../../../diagnostics/network/session_trace.h"
#include "ip_host_service.h"
#include "../platform/network_access.h"
#include "../platform/datagram_backend.h"
#include "../protocol/protocol.h"
#include "../server/server_login.h"
#include "../raknet/stock_socket_adapter.h"
#include "../player_limits.h"
#include "../../../diagnostics/network_performance.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/world_join_trace.h"

using PeerStartupFn = u32 (*)(void *, void *, u32, u32, u32);
using RakNetHostFn = int (*)(void *, u32, u32, u32);
using UploadQueuesFn = void (*)(void *);

constinit static NuMC3DS_Hook peer_startup_hook{};
constinit static NuMC3DS_Hook upload_queues_hook{};
constinit static void *pending_handler{};
constinit static void *active_handler{};
constinit static u32 pending_port{};
constinit static u32 pending_secondary_port{};
constinit static u32 pending_max_connections{};
constinit static u32 last_retry{};
constinit static u8 local_only_startup{};
constinit static u8 hosting{};

static u32 on_peer_startup(void *helper, void *peer, u32 max_connections, u32 port, u32 secondary_port) {
    if (local_only_startup) {
        static_cast<RakNetStartupView *>(helper)->started = 0;
        /* clear cached socket ports before deferred startup so the stock helper uses the requested game
           ports */
        static_cast<RakNetStartupView *>(helper)->port = -1;
        static_cast<RakNetStartupView *>(helper)->secondary_port = -1;
        return 0;
    }
    if (hosting) {
        /* RakNet allocates its remote-system records only during startup */
        max_connections = NETWORK_MAX_REMOTE_PLAYERS;
    } else if (stock_socket_adapter_ip_mode()) {
        /* Clients use an ephemeral socket even when the helper still caches
           the default listening ports from its initial construction */
        port = secondary_port = 0;
    }
    if (hosting || stock_socket_adapter_ip_mode()) {
        static_cast<RakNetStartupView *>(helper)->port = -1;
        static_cast<RakNetStartupView *>(helper)->secondary_port = -1;
    }
    return (reinterpret_cast<PeerStartupFn>(peer_startup_hook.trampoline))(helper, peer, max_connections, port,
                                                                           secondary_port);
}

static void update_pending_host() {
    if (!pending_handler) {
        return;
    }
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (last_retry && static_cast<u32>(now - last_retry) < 1000u) {
        return;
    }
    last_retry = now;
    if (network_access_update(now) != DATAGRAM_OK) {
        return;
    }
    void *instance;
    instance = static_cast<NetworkHandlerView *>(pending_handler)->instance;
    if (!instance) {
        return;
    }
    int result = reinterpret_cast<RakNetHostFn>(SEAM_RakNetInstance_host)(
        instance, pending_port, pending_secondary_port, pending_max_connections);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_ip_host_service_ip_start(result, pending_port));
    if (result) {
        pending_handler = nullptr;
    } else {
        void *peer = static_cast<RakNetInstanceView *>(instance)->peer;
        if (peer) {
            reinterpret_cast<void (*)(void *, u32, u8, u32)>(SEAM_RakPeer_shutdown)(peer, 0, 0, 0);
        }
    }
}

static void on_upload_queues(void *handler) {
    u32 started = network_performance_begin();
    world_join_trace_upload();
    if (handler == pending_handler) {
        update_pending_host();
    }
    reinterpret_cast<UploadQueuesFn>(upload_queues_hook.trampoline)(handler);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, network_performance_record(NET_PERF_UPLOAD, started, 0));
}

int ip_host_service_begin(void *handler, u32, u32, u32 max_connections, IpHostNetworkHostFn original) {
    if (!handler || !original) {
        return 0;
    }
    ip_host_service_stop();
    local_only_startup = 1;
    int result = original(handler, GAME_PORT, GAME_PORT_V6, max_connections);
    local_only_startup = 0;
    hosting = result != 0 && max_connections > 0u;
    if (hosting) {
        active_handler = handler;
        pending_handler = handler;
        pending_port = GAME_PORT;
        pending_secondary_port = GAME_PORT_V6;
        pending_max_connections = max_connections;
        last_retry = 0;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_ip_host_service_begin(result, 1, hosting, pending_handler != nullptr));
    return result;
}

void ip_host_service_stop() {
    server_login_reset();
    pending_handler = nullptr;
    active_handler = nullptr;
    pending_port = 0;
    pending_secondary_port = 0;
    pending_max_connections = 0;
    last_retry = 0;
    local_only_startup = 0;
    hosting = 0;
}

int ip_host_service_is_host() {
    return hosting != 0;
}

u32 ip_host_service_invite_capacity() {
    if (!hosting) {
        return 0;
    }
    return pending_max_connections < static_cast<int>(NETWORK_MAX_REMOTE_PLAYERS)
               ? pending_max_connections
               : static_cast<int>(NETWORK_MAX_REMOTE_PLAYERS);
}

int ip_host_service_set_player_limit(u32 players) {
    if (!players || players > NETWORK_MAX_PLAYERS) {
        return 0;
    }
    if (!hosting) {
        return 1;
    }
    void *instance = static_cast<NetworkHandlerView *>(active_handler)->instance;
    void *peer = instance ? static_cast<RakNetInstanceView *>(instance)->peer : nullptr;
    if (!peer) {
        return 0;
    }
    pending_max_connections = players - 1;
    if (!pending_handler) {
        reinterpret_cast<void (*)(void *, u32)>(SEAM_RakPeer_SetMaximumIncomingConnections)(peer,
                                                                                            pending_max_connections);
        static_cast<RakNetInstanceView *>(instance)->maximum_connections = pending_max_connections;
    }
    return 1;
}

u64 ip_host_service_peer_guid() {
    if (!active_handler) {
        return 0;
    }
    void *instance;
    instance = static_cast<NetworkHandlerView *>(active_handler)->instance;
    if (!instance) {
        return 0;
    }
    void *peer;
    peer = static_cast<RakNetInstanceView *>(instance)->peer;
    return peer ? static_cast<RakPeerView *>(peer)->guid : 0;
}

int ip_host_service_install() {
    zero(&peer_startup_hook, sizeof(peer_startup_hook));
    peer_startup_hook.target = SEAM_RakNetInstance_startup;
    peer_startup_hook.replacement = reinterpret_cast<u32>(on_peer_startup);
    peer_startup_hook.expected[0] = 0xE3510000u;
    peer_startup_hook.expected[1] = 0x03A0000Bu;
    if (s->host.install_hook(&peer_startup_hook)) {
        return -111;
    }
    zero(&upload_queues_hook, sizeof(upload_queues_hook));
    upload_queues_hook.target = SEAM_NetworkHandler_processUploadQueues;
    upload_queues_hook.replacement = reinterpret_cast<u32>(on_upload_queues);
    upload_queues_hook.expected[0] = 0xE92D4070u;
    upload_queues_hook.expected[1] = 0xE1A05000u;
    return s->host.install_hook(&upload_queues_hook) ? -112 : 0;
}
