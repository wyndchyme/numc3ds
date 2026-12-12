#include "../../../diagnostics/network/session_trace.h"
#include "../../../diagnostics/progress_trace.h"
#include "transport_selector.h"
#include "connection_route.h"
#include "../../resourcepack/server_pack_session.h"
#include "../../ui/framework/ui_localize.h"
#include "connection_progress.h"
#include "../../../diagnostics/network_debug.h"
#include "../raknet/stock_socket_adapter.h"
#include "ip_host_service.h"
#include "../platform/network_access.h"
#include "../platform/soc_udp_backend.h"
#include "../discovery/server_address.h"
#include "../discovery/server_row_adapter.h"
#include "../discovery/ip_announcement.h"
#include "../../commands/native_types.h"
#include "../../native_string.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../skin/remote_skin_service.h"
#include "../invites/invite_session.h"
#include "../invites/invite_connection.h"
#include "connection_failure.h"
#include "server_transfer.h"
#include "ui/screens/server_browser/server_network_status.h"

using NetworkHandlerHostFn = int (*)(void *, u32, u32, u32);
using NetworkHandlerConnectFn = int (*)(void *, short *, void *);
using SelectorStrCtorFn = void (*)(void *, const char *, u32 *);
using SelectorStrAssignFn = void (*)(void *, void *);
using SelectorStrDtorFn = void (*)(void *);
using RakNetInstanceDisconnectFn = void (*)(void *);
using NetworkHandlerDisconnectFn = void (*)(void *);
using ScreenChooserSetDisconnectFn = void (*)(void *, const NativeGstdString *, const NativeGstdString *,
                                              const NativeGstdString *);

constinit static NuMC3DS_Hook host_hook{};
constinit static NuMC3DS_Hook connect_hook{};
constinit static NuMC3DS_Hook disconnect_hook{};
constinit static NuMC3DS_Hook nh_disconnect_hook{};
constinit static NuMC3DS_Hook disconnect_screen_hook{};

constinit static TransportKind active_kind {};
constinit static char server_address[256]{};
constinit static u16 server_port{};
constinit static DatagramEndpoint selected_endpoint{};
constinit static u8 have_selected_endpoint{};
constinit static char selected_invite_code[INVITE_CODE_BYTES]{};
constinit static NuMC3DS_Hook join_readiness_hook{};

[[gnu::used, gnu::noinline]] static u32 external_join_state(u32 native_state) asm("external_join_state");
[[gnu::used, gnu::noinline]] static u32 external_join_state(u32 native_state) {
    return active_kind == TRANSPORT_IP ? 1u : native_state;
}

/* entry r0 has the join-state halfword at +24, return translated state in r0 and flags from comparison with 1
   preserve r1-r3/r12/lr and stack alignment around the translator */
[[gnu::naked]] static void on_external_join_readiness() {
    __asm__ volatile(
        "ldrh r0,[r0,#24]\n"
        "push {r1-r3,r12,lr}\n"
        "sub sp,sp,#4\n"
        "bl external_join_state\n"
        "add sp,sp,#4\n"
        "pop {r1-r3,r12,lr}\n"
        "cmp r0,#1\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_JoinScreen_readinessResume) "\n");
}

static const char *selector_kind_name(TransportKind kind) {
    return kind == TRANSPORT_IP ? "ip" : "offline";
}

static void select_remote_endpoint(const DatagramEndpoint *endpoint) {
    if (endpoint) {
        selected_endpoint = *endpoint;
        have_selected_endpoint = 1u;
    } else {
        zero(&selected_endpoint, sizeof(selected_endpoint));
        have_selected_endpoint = 0u;
        selected_invite_code[0] = 0;
    }
    if (selected_invite_code[0] && endpoint) {
        stock_socket_adapter_select_invite_remote(endpoint);
    } else {
        stock_socket_adapter_select_remote(endpoint);
    }
}

static int apply_remote_endpoint(void *connection, const DatagramEndpoint *endpoint) {
    NativeGstdString host;
    u32 scratch = 0;
    char text[96];
    if (!connection || !endpoint || !server_address_format(endpoint, text, sizeof(text), 0)) {
        return 0;
    }
    zero(&host, sizeof(host));
    reinterpret_cast<SelectorStrCtorFn>(SEAM_StrCtor)(&host, text, &scratch);
    if (!host.handle) {
        return 0;
    }
    reinterpret_cast<SelectorStrAssignFn>(SEAM_StrAssign)(&static_cast<ConnectionRoute *>(connection)->host, &host);
    reinterpret_cast<SelectorStrDtorFn>(SEAM_StrDtor)(&host);
    static_cast<ConnectionRoute *>(connection)->port = static_cast<u32>(endpoint->port);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_endpoint_override(text, endpoint->port));
    progress_trace_flush();
    return 1;
}

static void capture_server_address(const void *connection) {
    if (!connection) {
        return;
    }
    u32 handle = static_cast<const ConnectionRoute *>(connection)->host.handle;
    u32 port = static_cast<const ConnectionRoute *>(connection)->port;
    server_port = port <= 65535 ? static_cast<u16>(port) : 0;
    if (!handle) {
        server_address[0] = 0;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_VERBOSE, diagnostic_transport_selector_capture("<null>", port));
        progress_trace_flush();
        return;
    }
    u32 length = *reinterpret_cast<const u32 *>(handle - 4u);
    if (length >= sizeof(server_address)) {
        length = sizeof(server_address) - 1u;
    }
    cp(server_address, reinterpret_cast<const void *>(handle), length);
    server_address[length] = 0;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_VERBOSE, diagnostic_transport_selector_capture(server_address, port));
    progress_trace_flush();
}

static int transport_selector_set_kind(TransportKind kind) {
    int result;
    if (kind == TRANSPORT_IP) {
        result = stock_socket_adapter_set_ip_mode(1);
        if (result) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_set_kind("ip", result));
            progress_trace_flush();
            return result;
        }
        active_kind = TRANSPORT_IP;
        remote_skin_service_reset();
    } else {
        result = stock_socket_adapter_set_ip_mode(0);
        if (result) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_set_kind("offline", result));
            progress_trace_flush();
            return result;
        }
        active_kind = TRANSPORT_OFFLINE;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_VERBOSE,
                          diagnostic_transport_selector_set_kind_3(selector_kind_name(active_kind), 0));
    progress_trace_flush();
    return 0;
}

int transport_selector_select_external(const void *connection) {
    select_remote_endpoint(nullptr);
    server_address[0] = 0;
    server_port = 0;
    if (!connection) {
        return 0;
    }
    const auto &route = *static_cast<const ConnectionRoute *>(connection);
    const char *host;
    u32 length;
    if (!route.port || route.port > 65535 || !native_string_view(&route.host, &host, &length) ||
        length >= sizeof(server_address)) {
        return 0;
    }
    DatagramEndpoint endpoint;
    if (!server_address_parse(host, static_cast<u16>(route.port), &endpoint) &&
        !soc_resolve_hostname(host, static_cast<u16>(route.port), &endpoint)) {
        return 0;
    }
    capture_server_address(connection);
    select_remote_endpoint(&endpoint);
    return transport_selector_set_kind(TRANSPORT_IP) == 0;
}

int transport_selector_select_connection(const void *connection) {
    DatagramEndpoint endpoint;
    char code[INVITE_CODE_BYTES];
    if (server_row_adapter_invite_code(connection, code)) {
        capture_server_address(connection);
        select_remote_endpoint(nullptr);
        cp(selected_invite_code, code, sizeof(selected_invite_code));
        return transport_selector_set_kind(TRANSPORT_IP) == 0;
    }
    if (!server_row_adapter_connection_endpoint(connection, &endpoint)) {
        server_address[0] = 0;
        select_remote_endpoint(nullptr);
        (void)transport_selector_set_kind(TRANSPORT_OFFLINE);
        return connection &&
               (*static_cast<const u16 *>(connection) == 0u || *static_cast<const u16 *>(connection) == 4u);
    }
    capture_server_address(connection);
    selected_invite_code[0] = 0;
    select_remote_endpoint(&endpoint);
    if (transport_selector_set_kind(TRANSPORT_IP)) {
        return 0;
    }
    return 1;
}

static int on_network_handler_host(void *handler, u32 port, u32 secondary_port, u32 max_connections) {
    int shareable = max_connections > 0u;
    NetworkHandlerHostFn original = reinterpret_cast<NetworkHandlerHostFn>(host_hook.trampoline);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_host(reinterpret_cast<u32>(handler), port,
                                                                           secondary_port, max_connections));
    progress_trace_flush();
    connection_progress_reset();
    invite_connection_cancel();
    invite_session_stop();
    select_remote_endpoint(nullptr);
    ip_announcement_reset();
    if (shareable) {
        (void)transport_selector_set_kind(TRANSPORT_IP);
    } else {
        (void)transport_selector_set_kind(TRANSPORT_OFFLINE);
        network_access_release();
    }
    int result = ip_host_service_begin(handler, port, secondary_port, max_connections, original);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_host_result(result));
    progress_trace_flush();
    return result;
}

static int on_network_handler_connect(void *handler, short *connection, void *local) {
    DatagramEndpoint endpoint;
    u16 type = connection ? static_cast<u16>(*connection) : 0xffffu;
    int selected = 0;
    int external;
    int pending_ip = active_kind == TRANSPORT_IP && have_selected_endpoint;
    char code[INVITE_CODE_BYTES];
    if (!pending_ip && server_row_adapter_invite_code(connection, code)) {
        cp(selected_invite_code, code, sizeof(selected_invite_code));
    }
    int invite = (type == 1u || type == 2u || type == 5u) && selected_invite_code[0];
    if (invite) {
        external = invite_session_endpoint(selected_invite_code, &endpoint);
        if (!external) {
            ip_host_service_stop();
            connection_progress_begin();
            if (invite_connection_begin(selected_invite_code, handler, connection, local, on_network_handler_connect)) {
                return 1;
            }
            const auto error = invite_session_error();
            connection_progress_abort(error == INVITE_ERROR_NONE ? INVITE_ERROR_PLATFORM : error);
            return 0;
        }
    } else if (pending_ip) {
        endpoint = selected_endpoint;
        external = 1;
    } else {
        external = server_row_adapter_connection_endpoint(connection, &endpoint);
    }
    if (pending_ip || external || type == 1u || type == 2u || type == 5u) {
        selected = TRANSPORT_IP;
    } else if (type == 0u || type == 4u) {
        selected = TRANSPORT_OFFLINE;
    }
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, diagnostic_transport_connect(
                          handler, connection, local, type,
                          selected ? selector_kind_name(static_cast<enum TransportKind>(selected)) : "unsupported"));
    progress_trace_flush();
    NetworkHandlerConnectFn original = reinterpret_cast<NetworkHandlerConnectFn>(connect_hook.trampoline);
    int external_attempt = connection && (pending_ip || external || type == 1u || type == 2u || type == 5u);
    if (connection) {
        if (external_attempt) {
            ip_host_service_stop();
            if (external) {
                if (!invite) {
                    selected_invite_code[0] = 0;
                }
                select_remote_endpoint(&endpoint);
            }
            if (have_selected_endpoint) {
                *connection = selected_endpoint.family == DATAGRAM_IPV6 ? 2 : 1;
                if (!apply_remote_endpoint(connection, &selected_endpoint)) {
                    connection_progress_fail();
                    return 0;
                }
            }
            capture_server_address(connection);
            connection_progress_begin();
            (void)transport_selector_set_kind(TRANSPORT_IP);
        } else if (type == 0u || type == 4u) {
            if (type == 4u) {
                ip_host_service_stop();
            }
            server_address[0] = 0;
            select_remote_endpoint(nullptr);
            /* Connector type zero joins the local host, preserve that host's pending IP startup and existing
               sockets */
            if (ip_host_service_is_host()) {
                (void)transport_selector_set_kind(TRANSPORT_IP);
            } else {
                (void)transport_selector_set_kind(TRANSPORT_OFFLINE);
                network_access_release();
            }
        }
    }
    {
        int result = original(handler, connection, local);
        if (external_attempt && !result) {
            connection_progress_fail();
        }
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_connect_result(result));
        progress_trace_flush();
        return result;
    }
}

static void on_raknet_instance_disconnect(void *instance) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_transport_selector_disconnect(reinterpret_cast<u32>(instance),
                                                                   reinterpret_cast<u32>(__builtin_return_address(0)),
                                                                   selector_kind_name(active_kind)));
    progress_trace_flush();
    RakNetInstanceDisconnectFn original = reinterpret_cast<RakNetInstanceDisconnectFn>(disconnect_hook.trampoline);
    server_pack_session_reset();
    invite_connection_cancel();
    invite_session_stop();
    original(instance);
    ip_host_service_stop();
    ip_announcement_reset();
    remote_skin_service_reset();
    server_address[0] = 0;
    select_remote_endpoint(nullptr);
    (void)transport_selector_set_kind(TRANSPORT_OFFLINE);
}

static void on_network_handler_disconnect(void *handler) {
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, diagnostic_transport_selector_nh_disconnect(reinterpret_cast<u32>(handler),
                                                                  reinterpret_cast<u32>(__builtin_return_address(0))));
    progress_trace_flush();
    server_pack_session_reset();
    invite_connection_cancel();
    invite_session_stop();
    remote_skin_service_reset();
    reinterpret_cast<NetworkHandlerDisconnectFn>(nh_disconnect_hook.trampoline)(handler);
    ip_host_service_stop();
    ip_announcement_reset();
    network_access_release();
}

static void on_screen_chooser_set_disconnect_screen(void *chooser, const NativeGstdString *title,
                                                    const NativeGstdString *message, const NativeGstdString *param) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_transport_selector_set_disconnect_screen(
                              reinterpret_cast<u32>(chooser), reinterpret_cast<u32>(__builtin_return_address(0)), title,
                              message, param, selector_kind_name(active_kind)));
    progress_trace_flush();
    server_pack_session_reset();
    remote_skin_service_reset();
    server_transfer_request_leave();
    const auto invite_error = connection_failure_invite_override();
    if (server_pack_session_failure_pending()) {
        NativeGstdString localized = {};
        ui_localized_string("disconnectionScreen.resourcePack", nullptr, &localized.handle);
        reinterpret_cast<ScreenChooserSetDisconnectFn>(disconnect_screen_hook.trampoline)(chooser, title, &localized,
                                                                                          param);
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&localized);
    } else if (invite_error != INVITE_ERROR_NONE) {
        char reason[96];
        invite_error_label(reason, sizeof(reason), invite_error);
        NativeGstdString localized{};
        native_string_construct(&localized, reason);
        reinterpret_cast<ScreenChooserSetDisconnectFn>(disconnect_screen_hook.trampoline)(chooser, title, &localized,
                                                                                          param);
        native_string_release(&localized);
    } else {
        reinterpret_cast<ScreenChooserSetDisconnectFn>(disconnect_screen_hook.trampoline)(chooser, title, message,
                                                                                          param);
    }
}

void transport_selector_prepare_browser() {
    invite_connection_cancel();
    connection_progress_begin();
    server_address[0] = 0;
    select_remote_endpoint(nullptr);
    (void)transport_selector_set_kind(TRANSPORT_OFFLINE);
}

void transport_selector_set_browser_active(int) {
}

static int selector_install_hook(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 expected0, u32 expected1,
                                 const char *name) {
    int result = hook_install_pair(hook, target, reinterpret_cast<void *>(replacement), expected0, expected1);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_install_hook(name, target, result));
    progress_trace_flush();
    return result;
}

int transport_selector_install() {
    if (selector_install_hook(&join_readiness_hook, SEAM_external_join_readiness,
                              reinterpret_cast<u32>(on_external_join_readiness), 0xE1D001B8u, 0xE3500001u,
                              "external_join_readiness")) {
        return -92;
    }
    if (selector_install_hook(&host_hook, SEAM_NetworkHandler_host, reinterpret_cast<u32>(on_network_handler_host),
                              0xE92D4010u, 0xE1A04000u, "NetworkHandler_host")) {
        return -77;
    }
    if (selector_install_hook(&connect_hook, SEAM_NetworkHandler_connect,
                              reinterpret_cast<u32>(on_network_handler_connect), 0xE92D4070u, 0xE1A06000u,
                              "NetworkHandler_connect")) {
        return -78;
    }
    if (selector_install_hook(&disconnect_hook, SEAM_RakNetInstance_disconnect,
                              reinterpret_cast<u32>(on_raknet_instance_disconnect), 0xE92D47F0u, 0xE1A05000u,
                              "RakNetInstance_disconnect")) {
        return -79;
    }
    if (selector_install_hook(&nh_disconnect_hook, SEAM_NetworkHandler_disconnect,
                              reinterpret_cast<u32>(on_network_handler_disconnect), 0xE92D4010u, 0xE1A04000u,
                              "NetworkHandler_disconnect")) {
        return -89;
    }
    if (selector_install_hook(&disconnect_screen_hook, SEAM_ScreenChooser_setDisconnectScreen,
                              reinterpret_cast<u32>(on_screen_chooser_set_disconnect_screen), 0xE92D43F0u, 0xE24DD014u,
                              "ScreenChooser_setDisconnectScreen")) {
        return -91;
    }

    active_kind = TRANSPORT_OFFLINE;
    server_address[0] = 0;
    select_remote_endpoint(nullptr);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_transport_selector_install_done(selector_kind_name(active_kind)));
    progress_trace_flush();
    return 0;
}

int transport_selector_kind() {
    return static_cast<int>(active_kind);
}

const char *transport_selector_server_address() {
    return server_address;
}

u16 transport_selector_server_port() {
    return server_address[0] ? server_port : 0;
}
