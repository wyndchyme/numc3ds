#include "../../../diagnostics/network/discovery_trace.h"
#include "server_locator.h"
#include "../../../diagnostics/network_debug.h"

enum {
    LOCATOR_PING_INTERVAL_MS = 1000,
    LOCATOR_EXPIRY_MS = 10000,
};

static int grow_array(ServerLocator *locator, void **array, u32 *capacity, u32 required, u32 element_size) {
    if (required <= *capacity) {
        return 1;
    }
    if (!locator || !locator->allocate || !locator->release) {
        return 0;
    }
    u32 next_capacity = *capacity ? *capacity * 2u : 8u;
    while (next_capacity < required) {
        next_capacity *= 2u;
    }
    void *next = locator->allocate(next_capacity * element_size);
    if (!next) {
        return 0;
    }
    zero(next, next_capacity * element_size);
    if (*array) {
        u8 *dst = static_cast<u8 *>(next);
        u8 *src = static_cast<u8 *>(*array);
        for (u32 index = 0; index < (*capacity * element_size); index++) {
            dst[index] = src[index];
        }
        locator->release(*array);
    }
    *array = next;
    *capacity = next_capacity;
    return 1;
}

static int endpoint_in_custom_list(const ServerLocator *locator, const DatagramEndpoint *endpoint) {
    for (u32 index = 0; locator && index < locator->custom_count; index++) {
        if (datagram_endpoint_equal(&locator->custom_servers[index], endpoint)) {
            return 1;
        }
    }
    return 0;
}

static int send_ping(ServerLocator *locator, const DatagramEndpoint *destination, u32 now_ms) {
    u8 packet[64];
    DatagramBackend *backend = destination->family == DATAGRAM_IPV6 ? locator->ipv6 : locator->ipv4;
    if (!backend || backend->state != DATAGRAM_STARTED) {
        return DATAGRAM_NOT_STARTED;
    }
    u32 length;
    int result = discovery_build_unconnected_ping(packet, sizeof(packet), now_ms, locator->guid, &length);
    if (result) {
        return result;
    }
    return datagram_backend_send(backend, destination, packet, length);
}

static int send_all_pings(ServerLocator *locator, u32 now_ms) {
    static const u8 all_nodes[16] = {0xff, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    u32 broadcasts[16];
    u32 count = 0;
    DatagramEndpoint endpoint;
    int final_result = DATAGRAM_OK;
    datagram_endpoint_ipv4(&endpoint, 0xffffffffu, locator->ipv4_port);
    if (send_ping(locator, &endpoint, now_ms) != DATAGRAM_OK) {
        final_result = DATAGRAM_PLATFORM_ERROR;
    }
    if (locator->enumerate_ipv4) {
        count =
            locator->enumerate_ipv4(locator->platform_context, broadcasts, sizeof(broadcasts) / sizeof(broadcasts[0]));
    }
    if (count > sizeof(broadcasts) / sizeof(broadcasts[0])) {
        count = sizeof(broadcasts) / sizeof(broadcasts[0]);
    }
    for (u32 index = 0; index < count; index++) {
        if (broadcasts[index] == 0xffffffffu) {
            continue;
        }
        u32 prior;
        for (prior = 0; prior < index; prior++) {
            if (broadcasts[prior] == broadcasts[index]) {
                break;
            }
        }
        if (prior != index) {
            continue;
        }
        datagram_endpoint_ipv4(&endpoint, broadcasts[index], locator->ipv4_port);
        int result = send_ping(locator, &endpoint, now_ms);
        if (result != DATAGRAM_OK) {
            final_result = result;
        }
    }
    datagram_endpoint_ipv6(&endpoint, all_nodes, locator->ipv6_port, 0);
    if (locator->ipv6 && locator->ipv6->state == DATAGRAM_STARTED &&
        send_ping(locator, &endpoint, now_ms) != DATAGRAM_OK) {
        final_result = DATAGRAM_PLATFORM_ERROR;
    }
    for (u32 index = 0; index < locator->custom_count; index++) {
        int result = send_ping(locator, &locator->custom_servers[index], now_ms);
        if (result != DATAGRAM_OK) {
            final_result = result;
        }
    }
    locator->last_ping_ms = now_ms;
    return final_result;
}

static void expire_records(ServerLocator *locator, u32 now_ms) {
    u32 write_index = 0;
    for (u32 read_index = 0; read_index < locator->record_count; read_index++) {
        DiscoveryRecord *record = &locator->records[read_index];
        if (static_cast<u32>(now_ms - record->observed_ms) > LOCATOR_EXPIRY_MS) {
            continue;
        }
        if (write_index != read_index) {
            locator->records[write_index] = *record;
        }
        ++write_index;
    }
    locator->record_count = write_index;
}

static int record_update(ServerLocator *locator, const DiscoveryRecord *incoming) {
    for (u32 index = 0; index < locator->record_count; index++) {
        if (discovery_record_same_identity(&locator->records[index], incoming)) {
            locator->records[index] = *incoming;
            return 1;
        }
    }
    if (!grow_array(locator, reinterpret_cast<void **>(&locator->records), &locator->record_capacity,
                    locator->record_count + 1u, sizeof(DiscoveryRecord))) {
        return 0;
    }
    if (incoming->custom) {
        for (u32 index = locator->record_count; index > 0; index--) {
            locator->records[index] = locator->records[index - 1u];
        }
        locator->records[0] = *incoming;
    } else {
        locator->records[locator->record_count] = *incoming;
    }
    ++locator->record_count;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_locator_server_found(
                                            locator->record_count, incoming->name, incoming->world, incoming->protocol,
                                            static_cast<u32>(incoming->current_players), incoming->custom));
    return 1;
}

static int process_packet(ServerLocator *locator, const DatagramEndpoint *source, const u8 *packet, u32 length,
                          u32 now_ms) {
    if (length && packet[0] == 0x1cu && locator->finding) {
        DiscoveryRecord record;
        int result = discovery_decode_unconnected_pong(packet, length, &record);
        if (result) {
            return DATAGRAM_OK;
        }
        if (record.server_guid && record.server_guid == locator->guid) {
            return DATAGRAM_OK;
        }
        record.endpoint = *source;
        record.observed_ms = now_ms;
        record.custom = static_cast<u8>(endpoint_in_custom_list(locator, source));
        return record_update(locator, &record) ? DATAGRAM_OK : DATAGRAM_PLATFORM_ERROR;
    }
    return DATAGRAM_OK;
}

static int drain_backend(ServerLocator *locator, DatagramBackend *backend, u32 now_ms) {
    u8 packet[MAX_ANNOUNCEMENT_BYTES + 64u];
    int final_result = DATAGRAM_WOULD_BLOCK;
    if (!backend || backend->state != DATAGRAM_STARTED) {
        return final_result;
    }
    for (;;) {
        DatagramEndpoint source;
        u32 length = 0;
        int result = datagram_backend_receive(backend, &source, packet, sizeof(packet), &length);
        if (result == DATAGRAM_WOULD_BLOCK) {
            break;
        }
        if (result != DATAGRAM_OK) {
            return result;
        }
        final_result = process_packet(locator, &source, packet, length, now_ms);
        if (final_result != DATAGRAM_OK) {
            return final_result;
        }
    }
    return final_result;
}

void server_locator_init(ServerLocator *locator, DatagramBackend *ipv4, DatagramBackend *ipv6,
                         LocatorAllocateFn allocate, LocatorFreeFn release, LocatorEnumerateIpv4Fn enumerate_ipv4,
                         void *platform_context) {
    if (!locator) {
        return;
    }
    zero(locator, sizeof(*locator));
    locator->ipv4 = ipv4;
    locator->ipv6 = ipv6;
    locator->allocate = allocate;
    locator->release = release;
    locator->enumerate_ipv4 = enumerate_ipv4;
    locator->platform_context = platform_context;
}

static int activate_on_ports(ServerLocator *locator, u16 ipv4_port, u16 ipv6_port) {
    if (!locator || (!locator->ipv4 && !locator->ipv6)) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (locator->active && (locator->bound_ipv4_port != ipv4_port || locator->bound_ipv6_port != ipv6_port)) {
        datagram_backend_stop(locator->ipv4);
        datagram_backend_stop(locator->ipv6);
        locator->active = 0;
    }
    if (locator->active && (!locator->ipv4 || locator->ipv4->state == DATAGRAM_STARTED) &&
        (!locator->ipv6 || locator->ipv6->state == DATAGRAM_STARTED)) {
        return DATAGRAM_OK;
    }
    int result4 = datagram_backend_start(locator->ipv4, ipv4_port, 1);
    int result6 = datagram_backend_start(locator->ipv6, ipv6_port, 0);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_locator_activate(ipv4_port, result4, ipv6_port, result6));
    if (result4 != DATAGRAM_OK && result6 != DATAGRAM_OK) {
        locator->active = 0;
        return result4;
    }
    locator->active = 1;
    locator->bound_ipv4_port = ipv4_port;
    locator->bound_ipv6_port = ipv6_port;
    return DATAGRAM_OK;
}

int server_locator_activate(ServerLocator *locator) {
    return activate_on_ports(locator, 0, 0);
}

int server_locator_find_servers(ServerLocator *locator, u16 ipv4_port, u16 ipv6_port, u64 guid, u32 now_ms) {
    int result = server_locator_activate(locator);
    if (result != DATAGRAM_OK) {
        return result;
    }
    locator->ipv4_port = ipv4_port;
    locator->ipv6_port = ipv6_port;
    locator->guid = guid;
    locator->finding = 1;
    result = send_all_pings(locator, now_ms);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_locator_find_started(result, locator->custom_count));
    return result;
}

int server_locator_update(ServerLocator *locator, u32 now_ms) {
    if (!locator || !locator->active) {
        return DATAGRAM_NOT_STARTED;
    }
    if (locator->finding && static_cast<u32>(now_ms - locator->last_ping_ms) >= LOCATOR_PING_INTERVAL_MS) {
        activate_on_ports(locator, locator->bound_ipv4_port, locator->bound_ipv6_port);
    }
    expire_records(locator, now_ms);
    int result4 = drain_backend(locator, locator->ipv4, now_ms);
    int result6 = drain_backend(locator, locator->ipv6, now_ms);
    if (locator->finding && static_cast<u32>(now_ms - locator->last_ping_ms) >= LOCATOR_PING_INTERVAL_MS) {
        int ping_result = send_all_pings(locator, now_ms);
        if (ping_result != DATAGRAM_OK) {
            return ping_result;
        }
    }
    if (result4 < 0) {
        return result4;
    }
    if (result6 < 0) {
        return result6;
    }
    return result4 == DATAGRAM_OK || result6 == DATAGRAM_OK ? DATAGRAM_OK : DATAGRAM_WOULD_BLOCK;
}

void server_locator_stop_finding_servers(ServerLocator *locator) {
    if (!locator) {
        return;
    }
    locator->finding = 0;
}

void server_locator_deactivate(ServerLocator *locator) {
    if (!locator) {
        return;
    }
    datagram_backend_stop(locator->ipv4);
    datagram_backend_stop(locator->ipv6);
    locator->active = 0;
    locator->finding = 0;
    locator->bound_ipv4_port = 0;
    locator->bound_ipv6_port = 0;
}

void server_locator_destroy(ServerLocator *locator) {
    if (!locator) {
        return;
    }
    server_locator_deactivate(locator);
    if (locator->release) {
        if (locator->records) {
            locator->release(locator->records);
        }
        if (locator->custom_servers) {
            locator->release(locator->custom_servers);
        }
    }
    zero(locator, sizeof(*locator));
}

int server_locator_add_custom_server(ServerLocator *locator, const DatagramEndpoint *endpoint) {
    if (!locator || !endpoint || (endpoint->family != DATAGRAM_IPV4 && endpoint->family != DATAGRAM_IPV6)) {
        return 0;
    }
    if (endpoint_in_custom_list(locator, endpoint)) {
        return 1;
    }
    if (!grow_array(locator, reinterpret_cast<void **>(&locator->custom_servers), &locator->custom_capacity,
                    locator->custom_count + 1u, sizeof(DatagramEndpoint))) {
        return 0;
    }
    locator->custom_servers[locator->custom_count++] = *endpoint;
    if (locator->active && locator->finding) {
        (void)send_ping(locator, endpoint, locator->last_ping_ms);
    }
    return 1;
}

u32 server_locator_count(const ServerLocator *locator) {
    return locator ? locator->record_count : 0;
}

const DiscoveryRecord *server_locator_get(const ServerLocator *locator, u32 index) {
    if (!locator || index >= locator->record_count) {
        return nullptr;
    }
    return &locator->records[index];
}
