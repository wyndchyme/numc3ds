#ifndef NUMC3DS_DATAGRAM_BACKEND_H
#define NUMC3DS_DATAGRAM_BACKEND_H

#include "../protocol/types.h"

enum DatagramResult {
    DATAGRAM_OK = 0,
    DATAGRAM_WOULD_BLOCK = 1,
    DATAGRAM_DISCONNECTED = 2,
    DATAGRAM_PLATFORM_ERROR = -1,
    DATAGRAM_INVALID_ARGUMENT = -2,
    DATAGRAM_NOT_STARTED = -3,
    DATAGRAM_TOO_LARGE = -4
};

enum DatagramState { DATAGRAM_STOPPED = 0, DATAGRAM_STARTED = 1 };

enum DatagramAddressFamily { DATAGRAM_IPV4 = 4, DATAGRAM_IPV6 = 6 };

/* port and address_v4 are host-order numbers; address_v4 keeps the first octet in its high byte */
struct DatagramEndpoint {
    u8 family;
    u8 reserved;
    u16 port;
    u32 address_v4;
    u8 address_v6[16];
    u32 scope_id;
};

struct DatagramBackendOps {
    int (*start)(void *context, u16 port, int allow_broadcast);
    void (*stop)(void *context);
    int (*send)(void *context, const DatagramEndpoint *destination, const void *payload, u32 length);
    int (*receive)(void *context, DatagramEndpoint *source, void *payload, u32 capacity, u32 *length);
    int (*poll)(void *context, u32 timeout_ms);
};

struct DatagramBackend {
    const DatagramBackendOps *ops;
    void *context;
    u32 payload_limit;
    DatagramState state;
};

void datagram_backend_init(DatagramBackend *backend, const DatagramBackendOps *ops, void *context, u32 payload_limit);
int datagram_backend_start(DatagramBackend *backend, u16 port, int allow_broadcast);
void datagram_backend_stop(DatagramBackend *backend);
int datagram_backend_send(DatagramBackend *backend, const DatagramEndpoint *destination, const void *payload,
                          u32 length);
int datagram_backend_receive(DatagramBackend *backend, DatagramEndpoint *source, void *payload, u32 capacity,
                             u32 *length);
int datagram_backend_poll(DatagramBackend *backend, u32 timeout_ms);
void datagram_endpoint_ipv4(DatagramEndpoint *endpoint, u32 address_v4, u16 port);
void datagram_endpoint_ipv6(DatagramEndpoint *endpoint, const u8 address[16], u16 port, u32 scope_id);
int datagram_endpoint_equal(const DatagramEndpoint *left, const DatagramEndpoint *right);

#endif
