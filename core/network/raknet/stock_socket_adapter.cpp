#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../runtime/thread_identity.h"
#include "../../../diagnostics/network/raknet_trace.h"
#include "../../../diagnostics/progress_trace.h"
#include "../../../diagnostics/world_join_trace.h"
#include "stock_socket_adapter.h"
#include "ip_bind_context.h"
#include "socket_views.h"
#include "../../../diagnostics/network_debug.h"
#include "../discovery/server_address.h"
#include "../discovery/ip_announcement.h"
#include "../session/ip_host_service.h"
#include "../platform/datagram_backend.h"
#include "../platform/soc_udp_backend.h"
#include "../invites/invite_data_worker.h"
#include "../protocol/protocol.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

enum {
    STOCK_RNS2_RECEIVE_CAPACITY = 0x5d4,
    STOCK_RNS2_SOCKET_RECEIVE_BUFFER = 0x20000,
    STOCK_RNS2_RECEIVE_SOURCE_PORT = 14,
    /* MC3DS 1.9.19 RakPeer_runUpdateCycle and Bedrock RunUpdateCycle compare the
       socket send result with 10040 before advancing the MTU probe */
    STOCK_RNS2_MESSAGE_TOO_LARGE = 10040
};

using SystemAddressConstructorFn = void *(*)(void *, const char *, u32);
using SystemAddressFromStringFn = int (*)(void *, const char *, int);
using StockSocketDestructorFn = void *(*)(void *);
using StockSocketDeleteDestructorFn = void (*)(void *);
using ReceiveThreadFn = u32 (*)(void *);
using ReceiveResultFn = void (*)(void *, void *);

struct StockSocketBinding {
    StockSocketBinding *next;
    void *socket;
    SocUdpBackend soc;
    DatagramBackend datagram;
    u16 local_port;
    DatagramEndpoint remote;
    u32 has_remote;
    u32 invite_client;
};

constinit static StockSocketBinding *bindings{};
struct ReceiveContext {
    std::atomic<void *> thread;
    StockSocketBinding *binding;
    DatagramEndpoint source;
    u32 have_source;
};

constinit static ReceiveContext receive_contexts[16]{};
constinit static NuMC3DS_Hook initialize_hook{};
constinit static NuMC3DS_Hook send_hook{};
constinit static NuMC3DS_Hook receive_hook{};
constinit static NuMC3DS_Hook system_address_constructor_hook{};
constinit static NuMC3DS_Hook system_address_from_string_hook{};
constinit static NuMC3DS_Hook destructor_hook{};
constinit static NuMC3DS_Hook delete_destructor_hook{};
constinit static NuMC3DS_Hook receive_thread_hook{};
constinit static NuMC3DS_Hook receive_result_hook{};
constinit static u32 ip_mode{};
constinit static u32 socket_count{};
constinit static DatagramEndpoint selected_remote{};
constinit static u32 have_selected_remote{};
constinit static u32 selected_invite{};

static u16 byte_swap16(u16 value) {
    return static_cast<u16>((value << 8) | (value >> 8));
}

static u32 byte_swap32(u32 value) {
    return ((value & 0x000000ffu) << 24) | ((value & 0x0000ff00u) << 8) | ((value & 0x00ff0000u) >> 8) |
           ((value & 0xff000000u) >> 24);
}

static StockSocketBinding *binding_find(void *socket) {
    StockSocketBinding *binding = bindings;
    while (binding) {
        if (binding->socket == socket) {
            return binding;
        }
        binding = binding->next;
    }
    return nullptr;
}

static ReceiveContext *current_context(int create) {
    void *token = runtime_thread_identity();
    for (u32 index = 0; index < 16; index++) {
        if (receive_contexts[index].thread == token) {
            return &receive_contexts[index];
        }
    }
    if (!create) {
        return nullptr;
    }
    for (u32 index = 0; index < 16; index++) {
        if (numc3ds::try_transition(receive_contexts[index].thread, nullptr, token, std::memory_order_acq_rel,
                                    std::memory_order_acquire)) {
            return &receive_contexts[index];
        }
    }
    return nullptr;
}

static StockSocketBinding *current_binding() {
    ReceiveContext *context = current_context(0);
    return context ? context->binding : nullptr;
}

static u32 on_receive_thread(void *socket) {
    ReceiveContext *context = current_context(1);
    if (context) {
        context->binding = binding_find(socket);
    }
    u32 result = reinterpret_cast<ReceiveThreadFn>(receive_thread_hook.trampoline)(socket);
    if (context) {
        context->binding = nullptr;
        context->have_source = 0;
        context->thread = nullptr;
    }
    return result;
}

static void on_receive_result(void *socket, void *receive) {
    ReceiveContext *context = current_context(1);
    StockSocketBinding *previous = context ? context->binding : nullptr;
    if (context) {
        context->binding = binding_find(socket);
    }
    reinterpret_cast<ReceiveResultFn>(receive_result_hook.trampoline)(socket, receive);
    if (context) {
        context->binding = previous;
        context->have_source = 0;
        if (!previous) {
            context->thread = nullptr;
        }
    }
}

static StockSocketBinding *binding_create(void *socket, u16 local_port) {
    if (!socket || !s || !s->host.heap_alloc || !s->host.heap_free) {
        return nullptr;
    }
    StockSocketBinding *binding = static_cast<StockSocketBinding *>(s->host.heap_alloc(sizeof(*binding)));
    if (!binding) {
        return nullptr;
    }
    zero(binding, sizeof(*binding));
    binding->socket = socket;
    binding->local_port = local_port;
    soc_udp_backend_init(&binding->soc, have_selected_remote
                                            ? static_cast<DatagramAddressFamily>(selected_remote.family)
                                        : local_port == GAME_PORT_V6 ? DATAGRAM_IPV6
                                                                     : DATAGRAM_IPV4);
    binding->soc.reuse_address = 0;
    binding->soc.receive_buffer_bytes = STOCK_RNS2_SOCKET_RECEIVE_BUFFER;
    datagram_backend_init(&binding->datagram, soc_udp_backend_ops(), &binding->soc, SOC_SHARED_PAYLOAD_LIMIT);
    if (datagram_backend_start(&binding->datagram, local_port, 0) != DATAGRAM_OK) {
        s->host.heap_free(binding);
        return nullptr;
    }
    if (have_selected_remote) {
        binding->remote = selected_remote;
        binding->has_remote = 1u;
        binding->invite_client = selected_invite;
    }
    binding->next = bindings;
    bindings = binding;
    return binding;
}

static void binding_destroy(void *socket) {
    StockSocketBinding **link = &bindings;
    while (*link) {
        StockSocketBinding *binding = *link;
        if (binding->socket == socket) {
            *link = binding->next;
            datagram_backend_stop(&binding->datagram);
            s->host.heap_free(binding);
            return;
        }
        link = &binding->next;
    }
}

static void populate_ip_system_address(void *address, const DatagramEndpoint *endpoint) {
    u32 ipv4 = endpoint->family == DATAGRAM_IPV6 ? 0x7f000001u : endpoint->address_v4;
    RakNetSystemAddressView *view = static_cast<RakNetSystemAddressView *>(address);
    view->family = 2;
    view->port_network = byte_swap16(endpoint->port);
    view->address_network = byte_swap32(ipv4);
    view->port = endpoint->port;
    view->system_index = 0xffffu;
}

static int on_stock_socket_initialize(void *socket, void *descriptor) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_initialize(
                                            reinterpret_cast<u32>(socket), reinterpret_cast<u32>(descriptor), ip_mode));
    if (!socket || !descriptor) {
        return -1;
    }
    if (!ip_mode) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_initialize_without_ip_session());
        return -1;
    }
    u16 local_port;
    if (!ip_bind_context_port(socket, &local_port)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_initialize_without_bind_context());
        return -1;
    }
    if (ip_host_service_is_host() && !local_port) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_host_bind_refused_ephemeral());
        return -1;
    }
    if (!binding_create(socket, local_port)) {
        u32 operation = 0;
        s32 error = soc_udp_last_error(&operation);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_initialize_ip_failed(
                                                local_port, operation, static_cast<u32>(error)));
        return -1;
    }
    RakNetSocketView *view = static_cast<RakNetSocketView *>(socket);
    cp(&view->descriptor, descriptor, sizeof(view->descriptor));
    view->descriptor.port = local_port;
    view->mode = 2;
    SystemAddressConstructorFn address_constructor =
        reinterpret_cast<SystemAddressConstructorFn>(SEAM_RakNet_SystemAddress_constructorFromString);
    address_constructor(&view->address, "0.0.0.0", local_port);
    int result = 0;
    ++socket_count;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_initialize_ip_ok(local_port, socket_count));
    return result;
}

static int on_stock_socket_send(void *socket, void *parameters) {
    DatagramEndpoint destination;
    int result;

    if (!socket || static_cast<RakNetSocketView *>(socket)->mode != 2) {
        return -1;
    }
    if (!parameters) {
        return -1;
    }
    StockSocketBinding *binding = binding_find(socket);
    if (!binding) {
        return -1;
    }
    const RakNetSendParametersView *send = static_cast<const RakNetSendParametersView *>(parameters);
    void *payload;
    payload = send->payload;
    u32 length = send->length;
    const RakNetSystemAddressView *address;
    address = &send->address;
    if (length > STOCK_RNS2_RECEIVE_CAPACITY) {
        return STOCK_RNS2_MESSAGE_TOO_LARGE;
    }
    if (binding->has_remote) {
        destination = binding->remote;
    } else {
        if (address->family != 2) {
            return -1;
        }
        datagram_endpoint_ipv4(&destination, byte_swap32(address->address_network), byte_swap16(address->port_network));
    }
    u32 invite_token = invite_transport_endpoint_token(&destination);
    if (invite_token && (binding->invite_client || (binding->local_port == GAME_PORT && invite_data_active()))) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_handshake(1, &destination, payload, length));
        result = invite_data_send(invite_token, payload, length);
    } else {
        result = datagram_backend_send(&binding->datagram, &destination, payload, length);
    }
    world_join_trace_datagram_sent(result);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_packet(1, payload, length, result));
    if (result == DATAGRAM_TOO_LARGE) {
        return STOCK_RNS2_MESSAGE_TOO_LARGE;
    }
    return result == DATAGRAM_OK ? static_cast<int>(length) : -1;
}

static int on_stock_socket_receive(void *, void *receive, u32 capacity, u32 *length) {
    DatagramEndpoint source;
    u32 received = 0;

    StockSocketBinding *binding = current_binding();
    ReceiveContext *context = current_context(0);
    if (!binding) {
        return 0;
    }
    if (length) {
        *length = 0;
    }
    if (!receive || !length || !capacity || capacity > STOCK_RNS2_RECEIVE_CAPACITY) {
        return 0;
    }
    int result = DATAGRAM_WOULD_BLOCK;
    if (binding->invite_client || binding->local_port == GAME_PORT) {
        u32 token = 0;
        result = invite_data_receive(&token, receive, capacity, &received);
        if (result == DATAGRAM_OK) {
            invite_transport_virtual_endpoint(token, &source);
        }
    }
    if (result == DATAGRAM_WOULD_BLOCK && !binding->invite_client) {
        result = datagram_backend_receive(&binding->datagram, &source, receive, capacity, &received);
    }
    if (result == DATAGRAM_WOULD_BLOCK) {
        return 1;
    }
    if (result != DATAGRAM_OK) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_receive_error(result));
        return 0;
    }
    world_join_trace_datagram_received();
    if ((binding->local_port == GAME_PORT || binding->local_port == GAME_PORT_V6) &&
        ip_announcement_reply(&binding->datagram, &source, receive, received)) {
        *length = 0;
        return 1;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_packet(0, receive, received, DATAGRAM_OK));
    *length = received;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, {
        if (invite_transport_endpoint_token(&source)) {
            diagnostic_invite_handshake(0, &source, receive, received);
        }
    });
    if (context) {
        context->source = source;
        context->have_source = received != 0;
    }
    return 1;
}

static int adapter_parse_ipv4(const char *text, u32 *out) {
    u32 value = 0;
    u32 octet = 0;
    int octets = 0;
    int digits = 0;
    const char *p = text;
    if (!text || !out) {
        return 0;
    }
    while (*p) {
        char c = *p;
        if (c >= '0' && c <= '9') {
            octet = octet * 10u + static_cast<u32>(c - '0');
            if (octet > 255u) {
                return 0;
            }
            digits = 1;
            ++p;
        } else if (c == '.') {
            if (!digits) {
                return 0;
            }
            value = (value << 8) | octet;
            octet = 0;
            digits = 0;
            if (++octets > 3) {
                return 0;
            }
            ++p;
        } else {
            break;
        }
    }
    if (!digits || octets != 3) {
        return 0;
    }
    *out = (value << 8) | octet;
    return 1;
}

static int on_system_address_from_string(void *address, const char *text, int separator) {
    u32 parsed = 0;
    SystemAddressFromStringFn original =
        reinterpret_cast<SystemAddressFromStringFn>(system_address_from_string_hook.trampoline);
    int result = original(address, text, separator);
    if (ip_mode && address && adapter_parse_ipv4(text, &parsed)) {
        static_cast<RakNetSystemAddressView *>(address)->address_network = byte_swap32(parsed);
    }
    return result;
}

static void *on_system_address_constructor(void *address, const char *text, u32 port) {
    SystemAddressConstructorFn original;
    const DatagramEndpoint *mapped = nullptr;
    ReceiveContext *context = current_context(0);
    StockSocketBinding *binding = context ? context->binding : nullptr;
    DatagramEndpoint resolved;

    if (ip_mode && port == STOCK_RNS2_RECEIVE_SOURCE_PORT && text_equal_within(text, "10.0.0.1", 32)) {
        if (context && context->have_source) {
            mapped = &context->source;
        } else if (binding && binding->has_remote) {
            mapped = &binding->remote;
        }
    }
    if (mapped) {
        original = reinterpret_cast<SystemAddressConstructorFn>(system_address_constructor_hook.trampoline);
        original(address, "0.0.0.0", mapped->port);
        populate_ip_system_address(address, mapped);
        if (context) {
            context->have_source = 0;
        }
        return address;
    }
    original = reinterpret_cast<SystemAddressConstructorFn>(system_address_constructor_hook.trampoline);
    original(address, text, port);
    if (ip_mode && have_selected_remote && selected_remote.family == DATAGRAM_IPV6 && port == selected_remote.port) {
        populate_ip_system_address(address, &selected_remote);
        return address;
    }

    if (ip_mode && address && server_address_resolve(text, static_cast<u16>(port), &resolved)) {
        populate_ip_system_address(address, &resolved);
    }
    return address;
}

static void release_socket_reference(void *socket, int ip_socket) {
    if (!ip_socket) {
        return;
    }
    binding_destroy(socket);
    if (socket_count) {
        --socket_count;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_VERBOSE, diagnostic_stock_socket_adapter_release(socket_count));
}

static void *on_stock_socket_destructor(void *socket) {
    int ip_socket = socket && static_cast<RakNetSocketView *>(socket)->mode == 2;
    StockSocketDestructorFn original = reinterpret_cast<StockSocketDestructorFn>(destructor_hook.trampoline);
    if (ip_socket) {
        static_cast<RakNetSocketView *>(socket)->mode = 0;
        release_socket_reference(socket, 1);
    }
    socket = original(socket);
    return socket;
}

static void on_stock_socket_delete_destructor(void *socket) {
    int ip_socket = socket && static_cast<RakNetSocketView *>(socket)->mode == 2;
    StockSocketDeleteDestructorFn original =
        reinterpret_cast<StockSocketDeleteDestructorFn>(delete_destructor_hook.trampoline);
    if (ip_socket) {
        static_cast<RakNetSocketView *>(socket)->mode = 0;
        release_socket_reference(socket, 1);
    }
    original(socket);
}

int stock_socket_adapter_install() {
    zero(&initialize_hook, sizeof(initialize_hook));
    initialize_hook.target = SEAM_RakNetSocket2_3DS_initialize;
    initialize_hook.replacement = reinterpret_cast<u32>(on_stock_socket_initialize);
    initialize_hook.expected[0] = 0xE92D4030u;
    initialize_hook.expected[1] = 0xE1A05001u;
    if (s->host.install_hook(&initialize_hook)) {
        return -71;
    }

    zero(&send_hook, sizeof(send_hook));
    send_hook.target = SEAM_RakNetSocket2_3DS_send;
    send_hook.replacement = reinterpret_cast<u32>(on_stock_socket_send);
    send_hook.expected[0] = 0xE92D4010u;
    send_hook.expected[1] = 0xE5D0003Cu;
    if (s->host.install_hook(&send_hook)) {
        return -72;
    }

    zero(&receive_hook, sizeof(receive_hook));
    receive_hook.target = SEAM_RakNetSocket2_3DS_receiveFrom;
    receive_hook.replacement = reinterpret_cast<u32>(on_stock_socket_receive);
    receive_hook.expected[0] = 0xE92D4010u;
    receive_hook.expected[1] = 0xE5900008u;
    if (s->host.install_hook(&receive_hook)) {
        return -73;
    }

    zero(&receive_thread_hook, sizeof(receive_thread_hook));
    receive_thread_hook.target = SEAM_RakNetSocket2_3DS_receiveThread;
    receive_thread_hook.replacement = reinterpret_cast<u32>(on_receive_thread);
    receive_thread_hook.expected[0] = 0xE92D41F0u;
    receive_thread_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&receive_thread_hook)) {
        return -119;
    }

    zero(&receive_result_hook, sizeof(receive_result_hook));
    receive_result_hook.target = SEAM_RakNetSocket2_3DS_receiveResult;
    receive_result_hook.replacement = reinterpret_cast<u32>(on_receive_result);
    receive_result_hook.expected[0] = 0xE92D4070u;
    receive_result_hook.expected[1] = 0xE24DD010u;
    if (s->host.install_hook(&receive_result_hook)) {
        return -120;
    }

    zero(&system_address_constructor_hook, sizeof(system_address_constructor_hook));
    system_address_constructor_hook.target = SEAM_RakNet_SystemAddress_constructorFromString;
    system_address_constructor_hook.replacement = reinterpret_cast<u32>(on_system_address_constructor);
    system_address_constructor_hook.expected[0] = 0xE92D4070u;
    system_address_constructor_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&system_address_constructor_hook)) {
        return -74;
    }

    zero(&system_address_from_string_hook, sizeof(system_address_from_string_hook));
    system_address_from_string_hook.target = SEAM_RakNet_SystemAddress_fromString;
    system_address_from_string_hook.replacement = reinterpret_cast<u32>(on_system_address_from_string);
    system_address_from_string_hook.expected[0] = 0xE92D4070u;
    system_address_from_string_hook.expected[1] = 0xE1A05001u;
    if (s->host.install_hook(&system_address_from_string_hook)) {
        return -86;
    }

    zero(&destructor_hook, sizeof(destructor_hook));
    destructor_hook.target = SEAM_RakNetSocket2_3DS_destructor;
    destructor_hook.replacement = reinterpret_cast<u32>(on_stock_socket_destructor);
    destructor_hook.expected[0] = 0xE92D4010u;
    destructor_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&destructor_hook)) {
        return -75;
    }

    zero(&delete_destructor_hook, sizeof(delete_destructor_hook));
    delete_destructor_hook.target = SEAM_RakNetSocket2_3DS_destructorDelete;
    delete_destructor_hook.replacement = reinterpret_cast<u32>(on_stock_socket_delete_destructor);
    delete_destructor_hook.expected[0] = 0xE92D4010u;
    delete_destructor_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&delete_destructor_hook)) {
        return -76;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_stock_socket_adapter_install_done());
    return 0;
}

int stock_socket_adapter_set_ip_mode(int enabled) {
    ip_mode = enabled ? 1u : 0u;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_socket_ip_mode(ip_mode, socket_count));
    return 0;
}

int stock_socket_adapter_ip_mode() {
    return ip_mode != 0;
}

void stock_socket_adapter_select_remote(const DatagramEndpoint *endpoint) {
    selected_invite = 0;
    if (endpoint) {
        selected_remote = *endpoint;
        have_selected_remote = 1u;
    } else {
        zero(&selected_remote, sizeof(selected_remote));
        have_selected_remote = 0u;
    }
}

void stock_socket_adapter_select_invite_remote(const DatagramEndpoint *endpoint) {
    stock_socket_adapter_select_remote(endpoint);
    selected_invite = endpoint != nullptr;
}
