#ifndef NUMC3DS_SERVER_LOCATOR_H
#define NUMC3DS_SERVER_LOCATOR_H

#include "discovery.h"

using LocatorAllocateFn = void *(*)(u32 size);
using LocatorFreeFn = void (*)(void *memory);
using LocatorEnumerateIpv4Fn = u32 (*)(void *context, u32 *addresses, u32 capacity);

struct ServerLocator {
    DatagramBackend *ipv4;
    DatagramBackend *ipv6;
    LocatorAllocateFn allocate;
    LocatorFreeFn release;
    LocatorEnumerateIpv4Fn enumerate_ipv4;
    void *platform_context;
    DiscoveryRecord *records;
    u32 record_count;
    u32 record_capacity;
    DatagramEndpoint *custom_servers;
    u32 custom_count;
    u32 custom_capacity;
    u64 guid;
    u32 last_ping_ms;
    u16 ipv4_port;
    u16 ipv6_port;
    u16 bound_ipv4_port;
    u16 bound_ipv6_port;
    u8 active;
    u8 finding;
};

void server_locator_init(ServerLocator *locator, DatagramBackend *ipv4, DatagramBackend *ipv6,
                         LocatorAllocateFn allocate, LocatorFreeFn release, LocatorEnumerateIpv4Fn enumerate_ipv4,
                         void *platform_context);
int server_locator_activate(ServerLocator *locator);
int server_locator_find_servers(ServerLocator *locator, u16 ipv4_port, u16 ipv6_port, u64 guid, u32 now_ms);
int server_locator_update(ServerLocator *locator, u32 now_ms);
void server_locator_stop_finding_servers(ServerLocator *locator);
void server_locator_deactivate(ServerLocator *locator);
void server_locator_destroy(ServerLocator *locator);
int server_locator_add_custom_server(ServerLocator *locator, const DatagramEndpoint *endpoint);
u32 server_locator_count(const ServerLocator *locator);
const DiscoveryRecord *server_locator_get(const ServerLocator *locator, u32 index);

#endif
