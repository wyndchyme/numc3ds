#ifndef NUMC3DS_SOC_UDP_BACKEND_H
#define NUMC3DS_SOC_UDP_BACKEND_H

#include "datagram_backend.h"

enum {
    SOC_CONTEXT_SIZE_DEFAULT = 0x00100000,
    SOC_CONTEXT_ALIGNMENT = 0x00001000,
    SOC_SHARED_PAYLOAD_LIMIT = 0x000005d4,
};

struct SocUdpBackend {
    void *service;
    s32 socket_handle;
    s32 error;
    u32 error_operation;
    u32 receive_buffer_bytes;
    u8 family;
    u8 started;
    u8 nonblocking;
    u8 broadcast_requested;
    u8 reuse_address;
};

void soc_udp_backend_init(SocUdpBackend *backend, DatagramAddressFamily family);
const DatagramBackendOps *soc_udp_backend_ops();
s32 soc_udp_last_error(u32 *operation);
void soc_udp_clear_error();
DatagramBackend *soc_udp_locator_ipv4_backend();
DatagramBackend *soc_udp_locator_ipv6_backend();
u32 soc_udp_enumerate_ipv4_broadcasts(void *context, u32 *addresses, u32 capacity);
int soc_resolve_ipv4_hostname(const char *hostname, u16 port, DatagramEndpoint *endpoint);
int soc_resolve_hostname(const char *hostname, u16 port, DatagramEndpoint *endpoint);
int soc_udp_local_endpoint(SocUdpBackend *backend, DatagramEndpoint *endpoint);

#endif
