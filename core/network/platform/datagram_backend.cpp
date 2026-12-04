#include "datagram_backend.h"

static void endpoint_clear(DatagramEndpoint *endpoint) {
    if (!endpoint) {
        return;
    }
    endpoint->family = 0;
    endpoint->reserved = 0;
    endpoint->port = 0;
    endpoint->address_v4 = 0;
    for (u32 index = 0; index < 16; index++) {
        endpoint->address_v6[index] = 0;
    }
    endpoint->scope_id = 0;
}

void datagram_endpoint_ipv4(DatagramEndpoint *endpoint, u32 address_v4, u16 port) {
    endpoint_clear(endpoint);
    if (!endpoint) {
        return;
    }
    endpoint->family = DATAGRAM_IPV4;
    endpoint->address_v4 = address_v4;
    endpoint->port = port;
}

void datagram_endpoint_ipv6(DatagramEndpoint *endpoint, const u8 address[16], u16 port, u32 scope_id) {
    endpoint_clear(endpoint);
    if (!endpoint || !address) {
        return;
    }
    endpoint->family = DATAGRAM_IPV6;
    endpoint->port = port;
    endpoint->scope_id = scope_id;
    for (u32 index = 0; index < 16; index++) {
        endpoint->address_v6[index] = address[index];
    }
}

int datagram_endpoint_equal(const DatagramEndpoint *left, const DatagramEndpoint *right) {
    if (!left || !right || left->family != right->family || left->port != right->port) {
        return 0;
    }
    if (left->family == DATAGRAM_IPV4) {
        return left->address_v4 == right->address_v4;
    }
    if (left->family != DATAGRAM_IPV6 || left->scope_id != right->scope_id) {
        return 0;
    }
    for (u32 index = 0; index < 16; index++) {
        if (left->address_v6[index] != right->address_v6[index]) {
            return 0;
        }
    }
    return 1;
}

void datagram_backend_init(DatagramBackend *backend, const DatagramBackendOps *ops, void *context, u32 payload_limit) {
    if (!backend) {
        return;
    }
    backend->ops = ops;
    backend->context = context;
    backend->payload_limit = payload_limit;
    backend->state = DATAGRAM_STOPPED;
}

int datagram_backend_start(DatagramBackend *backend, u16 port, int allow_broadcast) {
    if (!backend || !backend->ops || !backend->ops->start) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (backend->state == DATAGRAM_STARTED) {
        return DATAGRAM_OK;
    }
    int result = backend->ops->start(backend->context, port, allow_broadcast);
    if (result == DATAGRAM_OK) {
        backend->state = DATAGRAM_STARTED;
    }
    return result;
}

void datagram_backend_stop(DatagramBackend *backend) {
    if (!backend) {
        return;
    }
    if (backend->state == DATAGRAM_STARTED && backend->ops && backend->ops->stop) {
        backend->ops->stop(backend->context);
    }
    backend->state = DATAGRAM_STOPPED;
}

int datagram_backend_send(DatagramBackend *backend, const DatagramEndpoint *destination, const void *payload,
                          u32 length) {
    if (!backend || backend->state != DATAGRAM_STARTED || !backend->ops || !backend->ops->send) {
        return DATAGRAM_NOT_STARTED;
    }
    if (!destination || (length && !payload)) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (backend->payload_limit && length > backend->payload_limit) {
        return DATAGRAM_TOO_LARGE;
    }
    return backend->ops->send(backend->context, destination, payload, length);
}

int datagram_backend_receive(DatagramBackend *backend, DatagramEndpoint *source, void *payload, u32 capacity,
                             u32 *length) {
    if (length) {
        *length = 0;
    }
    if (!backend || backend->state != DATAGRAM_STARTED || !backend->ops || !backend->ops->receive) {
        return DATAGRAM_NOT_STARTED;
    }
    if (!source || (capacity && !payload)) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    return backend->ops->receive(backend->context, source, payload, capacity, length);
}

int datagram_backend_poll(DatagramBackend *backend, u32 timeout_ms) {
    if (!backend || backend->state != DATAGRAM_STARTED || !backend->ops || !backend->ops->poll) {
        return DATAGRAM_NOT_STARTED;
    }
    return backend->ops->poll(backend->context, timeout_ms);
}
