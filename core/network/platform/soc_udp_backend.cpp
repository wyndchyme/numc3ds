#include <atomic>
#include <cstddef>
#include <3ds/types.h>
#include <3ds.h>
#include "../../../diagnostics/progress_trace.h"
#include "../protocol/byte_order.h"
#include "soc_udp_backend.h"
#include "network_access.h"
#include "soc_service.h"
#include "../../seams.h"

enum {
    SOC_CONTEXT_SHRINK_STEP = 0x20000,
    SOC_RECEIVE_BUFFER_MIN = 32767,
    SOC_RECEIVE_BUFFER_STEP = 16384,
    SOC_V4_SIZE = 8,
    SOC_V6_SIZE = 28,
    SOC_SMALL_IO_LIMIT = 0x2000,
    SOC_LARGEST_DATAGRAM = 0x01000000,
};

/* libctru's IPC_MakeHeader as a constant expression, so command headers can be enumerators */
static constexpr int soc_command(int id, int normal, int translate) {
    return id << 16 | normal << 6 | translate;
}

enum {
    SOC_INIT = soc_command(0x1, 1, 4),
    SOC_SOCKET = soc_command(0x2, 3, 2),
    SOC_BIND = soc_command(0x5, 2, 4),
    SOC_RECV_FROM = soc_command(0x7, 4, 4),
    SOC_RECV_FROM_SMALL = soc_command(0x8, 4, 2),
    SOC_SEND_TO = soc_command(0x9, 4, 6),
    SOC_SEND_TO_SMALL = soc_command(0xA, 4, 6),
    SOC_CLOSE = soc_command(0xB, 1, 2),
    SOC_GET_ADDR_INFO = soc_command(0xF, 4, 6),
    SOC_GET_SOCKET_OPTION = soc_command(0x11, 4, 2),
    SOC_SET_SOCKET_OPTION = soc_command(0x12, 4, 4),
    SOC_FCNTL = soc_command(0x13, 3, 2),
    SOC_POLL = soc_command(0x14, 2, 4),
    SOC_GET_SOCKET_NAME = soc_command(0x17, 2, 2),
    SOC_GET_NETWORK_OPTION = soc_command(0x1A, 3, 0),
};

/* soc:U socket address: length, family, big-endian port, then the address bytes, IPv4 uses the first four */
struct SocAddress {
    u8 length;
    u8 family;
    u8 port[2];
    u8 address[16];
    u8 reserved[4];
    u8 scope_id[4];
};

static_assert(sizeof(SocAddress) == SOC_V6_SIZE, "soc:U socket address size");
static_assert(offsetof(SocAddress, address) == 4, "soc:U address bytes");
static_assert(offsetof(SocAddress, scope_id) == 24, "soc:U IPv6 scope");

/* soc:U getaddrinfo record */
struct SocAddressInfo {
    s32 flags;
    s32 family;
    s32 socket_type;
    s32 protocol;
    u32 address_length;
    char canonical_name[256];
    SocAddress address;
};

static_assert(sizeof(SocAddressInfo) == 0x130, "soc:U addrinfo size");
static_assert(offsetof(SocAddressInfo, family) == 4, "soc:U addrinfo family");
static_assert(offsetof(SocAddressInfo, address_length) == 16, "soc:U addrinfo address length");
static_assert(offsetof(SocAddressInfo, address) == 0x114, "soc:U addrinfo address");

struct SocPollDescriptor {
    s32 socket;
    u32 events;
    u32 ready_events;
};

/* GetNetworkOpt 0xfffe/0x4003: the primary IPv4 interface, in network byte order */
struct SocIpInfo {
    u8 address[4];
    u8 netmask[4];
    u8 broadcast[4];
};

struct SocService {
    Handle handle;
    Handle memory;
    u32 address;
    u32 raw;
    u32 size;
    /* set with release ordering once handle and memory are usable */
    std::atomic_int ready;
};

using GameMemallocExFn = void *(*)(u32, u32, u32, u32);
using GameFreeFn = void (*)(void *);

constinit static SocService shared_service{};
constinit static std::atomic_flag service_starting{};
constinit static SocUdpBackend locator_v4_socket{};
constinit static SocUdpBackend locator_v6_socket{};
constinit static DatagramBackend locator_v4_backend{};
constinit static DatagramBackend locator_v6_backend{};
constinit static int prepared{};
constinit static s32 last_error{};
constinit static u32 last_operation{};

s32 soc_udp_last_error(u32 *operation) {
    if (operation) {
        *operation = last_operation;
    }
    if (last_error) {
        return last_error;
    }
    if (locator_v4_socket.error) {
        if (operation) {
            *operation = locator_v4_socket.error_operation;
        }
        return locator_v4_socket.error;
    }

    if ((!locator_v4_socket.started || locator_v6_socket.started) && locator_v6_socket.error) {
        if (operation) {
            *operation = locator_v6_socket.error_operation;
        }
        return locator_v6_socket.error;
    }
    return 0;
}

void soc_udp_clear_error() {
    last_error = 0;
    last_operation = 0;
    locator_v4_socket.error = 0;
    locator_v4_socket.error_operation = 0;
    locator_v6_socket.error = 0;
    locator_v6_socket.error_operation = 0;
}

static void record_error(SocUdpBackend *backend, u32 operation, s32 result) {
    if (result >= 0 || result == SOC_AGAIN) {
        return;
    }
    if (backend) {
        backend->error = result;
        backend->error_operation = operation;
    }
    if (backend != &locator_v4_socket && backend != &locator_v6_socket) {
        last_error = result;
        last_operation = operation;
    }
}

static Result send_sync(Handle handle, SocUdpBackend *backend) {
    u32 *command = getThreadCommandBuffer();
    u32 operation = command[0];
    int lifecycle = operation == SOC_INIT || operation == SOC_SOCKET || operation == SOC_BIND ||
                    operation == SOC_CLOSE || operation == SOC_GET_ADDR_INFO || operation == SOC_GET_NETWORK_OPTION;
    if (lifecycle) {
        progress_trace("soc", "request", "", operation, backend ? backend->family : 0, 0);
    }
    Result result = svcSendSyncRequest(handle);
    if (lifecycle || R_FAILED(result) || static_cast<s32>(command[1]) < 0) {
        progress_trace("soc", "ipc-result", "", operation, 0, result);
        progress_trace("soc", "service-result", "", operation, command[2], static_cast<s32>(command[1]));
    }

    if (operation != SOC_GET_ADDR_INFO) {
        record_error(backend, operation, R_FAILED(result) ? result : static_cast<s32>(command[1]));
        if (R_SUCCEEDED(result) && command[1] == 0 && operation != SOC_INIT) {
            record_error(backend, operation, static_cast<s32>(command[2]));
        }
    }
    return result;
}

/* the IPC result word, or the socket result when the IPC call itself succeeded */
static s32 command_value(const u32 *command) {
    s32 value = static_cast<s32>(command[1]);
    return value ? value : static_cast<s32>(command[2]);
}

static int command_status(const u32 *command) {
    s32 value = command_value(command);
    if (value == SOC_AGAIN) {
        return DATAGRAM_WOULD_BLOCK;
    }
    return value < 0 ? DATAGRAM_PLATFORM_ERROR : DATAGRAM_OK;
}

static void service_clear(SocService *service) {
    service->handle = 0;
    service->memory = 0;
    service->address = 0;
    service->raw = 0;
    service->size = 0;
}

static int service_start_owned(SocService *service) {
    GameMemallocExFn allocate = reinterpret_cast<GameMemallocExFn>(SEAM_Heap_alloc);
    u32 alloc_size = SOC_CONTEXT_SIZE_DEFAULT + SOC_CONTEXT_ALIGNMENT;
    s32 result = network_access_update(reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)());
    if (result != DATAGRAM_OK) {
        return result;
    }
    if (std::atomic_load_explicit(&service->ready, std::memory_order_acquire)) {
        return DATAGRAM_OK;
    }
    service_clear(service);
    while (alloc_size >= static_cast<int>(SOC_CONTEXT_ALIGNMENT) + static_cast<int>(SOC_CONTEXT_SHRINK_STEP)) {
        service->raw = reinterpret_cast<u32>(allocate(alloc_size, 0, 4, 0));
        if (!service->raw) {
            service->raw = reinterpret_cast<u32>(allocate(alloc_size, 1, 4, 0));
        }
        if (service->raw) {
            break;
        }
        alloc_size >>= 1;
    }
    if (!service->raw) {
        record_error(nullptr, 1, -1);
        return DATAGRAM_PLATFORM_ERROR;
    }
    service->address = (service->raw + SOC_CONTEXT_ALIGNMENT - 1u) & ~(SOC_CONTEXT_ALIGNMENT - 1u);
    service->size = (alloc_size - (service->address - service->raw)) & ~(SOC_CONTEXT_ALIGNMENT - 1u);
    /* soc:U maps the block; this process keeps no access of its own, as libctru's socInit does */
    result = svcCreateMemoryBlock(&service->memory, service->address, service->size, static_cast<MemPerm>(0),
                                  MEMPERM_READWRITE);
    {
        if (R_FAILED(result) || !service->memory) {
            record_error(nullptr, 0x1eu, result);
            goto failed;
        }
        result = srvInit();
        if (R_SUCCEEDED(result)) {
            result = srvGetServiceHandle(&service->handle, "soc:U");
            srvExit();
        }
        if (R_FAILED(result) || !service->handle) {
            record_error(nullptr, 0x50100u, result);
            goto failed;
        }
        u32 *command = getThreadCommandBuffer();
        command[0] = SOC_INIT;
        command[1] = service->size;
        command[2] = IPC_Desc_CurProcessId();
        command[4] = IPC_Desc_SharedHandles(1);
        command[5] = service->memory;
        result = send_sync(service->handle, nullptr);
        if (R_FAILED(result) || static_cast<s32>(command[1]) < 0) {
            goto failed;
        }
        std::atomic_store_explicit(&service->ready, 1, std::memory_order_release);
        return DATAGRAM_OK;
    }
failed:
    if (service->handle) {
        svcCloseHandle(service->handle);
    }
    if (service->memory) {
        svcCloseHandle(service->memory);
    }
    if (service->raw) {
        reinterpret_cast<GameFreeFn>(SEAM_operator_delete)(reinterpret_cast<void *>(service->raw));
    }
    service_clear(service);
    return DATAGRAM_PLATFORM_ERROR;
}

static int service_start(SocService *service) {
    if (std::atomic_load_explicit(&service->ready, std::memory_order_acquire)) {
        return DATAGRAM_OK;
    }
    if (std::atomic_flag_test_and_set_explicit(&service_starting, std::memory_order_acquire)) {
        return DATAGRAM_WOULD_BLOCK;
    }
    int result = service_start_owned(service);
    std::atomic_flag_clear_explicit(&service_starting, std::memory_order_release);
    return result;
}

int soc_service_handle(Handle *handle) {
    if (!handle || service_start(&shared_service) != DATAGRAM_OK) {
        return 0;
    }
    *handle = shared_service.handle;
    return 1;
}

int soc_service_resolve_ipv4(const char *hostname, u32 *address) {
    DatagramEndpoint endpoint;
    if (!address || !soc_resolve_ipv4_hostname(hostname, 1, &endpoint)) {
        return 0;
    }
    *address = endpoint.address_v4;
    return 1;
}

static u32 endpoint_to_address(SocAddress *output, const DatagramEndpoint *endpoint) {
    zero(output, sizeof(*output));
    store_be16(output->port, endpoint->port);
    if (endpoint->family == DATAGRAM_IPV6) {
        output->length = SOC_V6_SIZE;
        output->family = SOC_AF_INET6;
        cp(output->address, endpoint->address_v6, sizeof(endpoint->address_v6));
        store_le32(output->scope_id, endpoint->scope_id);
        return SOC_V6_SIZE;
    }
    output->length = SOC_V4_SIZE;
    output->family = SOC_AF_INET;
    store_be32(output->address, endpoint->address_v4);
    return SOC_V4_SIZE;
}

static int address_to_endpoint(const SocAddress *input, DatagramEndpoint *endpoint) {
    if (input->family == SOC_AF_INET && input->length >= SOC_V4_SIZE) {
        datagram_endpoint_ipv4(endpoint, load_be32(input->address), load_be16(input->port));
        return DATAGRAM_OK;
    }
    if (input->family == SOC_AF_INET6 && input->length >= SOC_V6_SIZE) {
        datagram_endpoint_ipv6(endpoint, input->address, load_be16(input->port), load_le32(input->scope_id));
        return DATAGRAM_OK;
    }
    return DATAGRAM_PLATFORM_ERROR;
}

static int open_socket(SocUdpBackend *backend) {
    SocService *service = static_cast<SocService *>(backend->service);
    u32 *command = getThreadCommandBuffer();
    command[0] = SOC_SOCKET;
    command[1] = backend->family == DATAGRAM_IPV6 ? SOC_AF_INET6 : SOC_AF_INET;
    command[2] = SOC_SOCK_DGRAM;
    command[3] = 0;
    command[4] = IPC_Desc_CurProcessId();
    Result result = send_sync(service->handle, backend);
    if (R_FAILED(result) || static_cast<s32>(command[1]) < 0 || static_cast<s32>(command[2]) < 0) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    backend->socket_handle = static_cast<s32>(command[2]);
    return DATAGRAM_OK;
}

static int set_nonblocking(SocUdpBackend *backend) {
    SocService *service = static_cast<SocService *>(backend->service);
    u32 *command = getThreadCommandBuffer();
    command[0] = SOC_FCNTL;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = SOC_F_SETFL;
    command[3] = SOC_O_NONBLOCK;
    command[4] = IPC_Desc_CurProcessId();
    Result result = send_sync(service->handle, backend);
    if (R_FAILED(result) || static_cast<s32>(command[1]) < 0 || static_cast<s32>(command[2]) < 0) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    backend->nonblocking = 1;
    return DATAGRAM_OK;
}

static int set_socket_option(SocUdpBackend *backend, u32 option, u32 value) {
    SocService *service = static_cast<SocService *>(backend->service);
    u32 *command = getThreadCommandBuffer();
    command[0] = SOC_SET_SOCKET_OPTION;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = SOC_SOL_SOCKET;
    command[3] = option;
    command[4] = sizeof(value);
    command[5] = IPC_Desc_CurProcessId();
    command[6] = 0;
    command[7] = IPC_Desc_StaticBuffer(sizeof(value), 9);
    command[8] = reinterpret_cast<u32>(&value);
    Result result = send_sync(service->handle, backend);
    return R_FAILED(result) || command_status(command) != DATAGRAM_OK ? DATAGRAM_PLATFORM_ERROR : DATAGRAM_OK;
}

static int set_broadcast(SocUdpBackend *backend) {
    s32 saved_error = last_error;
    u32 saved_operation = last_operation;
    s32 saved_socket_error = backend->error;
    u32 saved_socket_operation = backend->error_operation;
    int result = set_socket_option(backend, SOC_SO_BROADCAST, 1);
    const u32 *command = getThreadCommandBuffer();
    /* a stack without the broadcast option still sends to unicast hosts */
    if (result != DATAGRAM_OK && command[1] == 0 && static_cast<s32>(command[2]) == SOC_NO_PROTOCOL_OPTION) {
        last_error = saved_error;
        last_operation = saved_operation;
        backend->error = saved_socket_error;
        backend->error_operation = saved_socket_operation;
        return DATAGRAM_OK;
    }
    return result;
}

static void set_receive_buffer(SocUdpBackend *backend) {
    s32 saved_error = last_error;
    u32 saved_operation = last_operation;
    u32 bytes = backend->receive_buffer_bytes;
    int result = DATAGRAM_PLATFORM_ERROR;
    while (bytes >= SOC_RECEIVE_BUFFER_MIN) {
        result = set_socket_option(backend, SOC_SO_RCVBUF, bytes);
        if (result == DATAGRAM_OK || bytes == SOC_RECEIVE_BUFFER_MIN) {
            break;
        }
        bytes = bytes - SOC_RECEIVE_BUFFER_MIN <= SOC_RECEIVE_BUFFER_STEP
                    ? static_cast<u32>(SOC_RECEIVE_BUFFER_MIN)
                    : bytes - SOC_RECEIVE_BUFFER_STEP;
    }
    u32 actual = 0;
    if (result == DATAGRAM_OK) {
        SocService *service = static_cast<SocService *>(backend->service);
        u32 *command = getThreadCommandBuffer();
        u32 *buffers = getThreadStaticBuffers();
        u32 saved[2] = {buffers[0], buffers[1]};
        command[0] = SOC_GET_SOCKET_OPTION;
        command[1] = static_cast<u32>(backend->socket_handle);
        command[2] = SOC_SOL_SOCKET;
        command[3] = SOC_SO_RCVBUF;
        command[4] = sizeof(actual);
        command[5] = IPC_Desc_CurProcessId();
        buffers[0] = IPC_Desc_StaticBuffer(sizeof(actual), 0);
        buffers[1] = reinterpret_cast<u32>(&actual);
        Result status = send_sync(service->handle, backend);
        buffers[0] = saved[0];
        buffers[1] = saved[1];
        if (R_FAILED(status) || command_status(command) != DATAGRAM_OK || command[3] != sizeof(actual)) {
            actual = 0;
        }
    }
    progress_trace("soc", "receive-buffer", "", bytes, actual, result);
    last_error = saved_error;
    last_operation = saved_operation;
}

static int bind_socket(SocUdpBackend *backend, u16 port) {
    SocService *service = static_cast<SocService *>(backend->service);
    DatagramEndpoint endpoint;
    SocAddress address;
    const u8 any_ipv6[16] = {};
    if (backend->family == DATAGRAM_IPV6) {
        datagram_endpoint_ipv6(&endpoint, any_ipv6, port, 0);
    } else {
        datagram_endpoint_ipv4(&endpoint, 0, port);
    }
    u32 size = endpoint_to_address(&address, &endpoint);
    u32 *command = getThreadCommandBuffer();
    command[0] = SOC_BIND;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = size;
    command[3] = IPC_Desc_CurProcessId();
    command[5] = IPC_Desc_StaticBuffer(size, 0);
    command[6] = reinterpret_cast<u32>(&address);
    Result result = send_sync(service->handle, backend);
    return R_FAILED(result) || command_status(command) != DATAGRAM_OK ? DATAGRAM_PLATFORM_ERROR : DATAGRAM_OK;
}

static void close_socket(SocUdpBackend *backend) {
    if (!backend || backend->socket_handle < 0) {
        return;
    }
    SocService *service = static_cast<SocService *>(backend->service);
    u32 *command = getThreadCommandBuffer();
    command[0] = SOC_CLOSE;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = IPC_Desc_CurProcessId();
    if (service && service->handle) {
        send_sync(service->handle, backend);
    }
    backend->socket_handle = -1;
}

static int socket_start(void *context, u16 port, int allow_broadcast) {
    SocUdpBackend *backend = static_cast<SocUdpBackend *>(context);
    if (!backend || backend->started) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (service_start(static_cast<SocService *>(backend->service)) != DATAGRAM_OK) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    backend->error = 0;
    backend->error_operation = 0;
    backend->broadcast_requested = static_cast<u8>(allow_broadcast != 0);
    if (open_socket(backend) != DATAGRAM_OK || set_nonblocking(backend) != DATAGRAM_OK ||
        (backend->reuse_address && set_socket_option(backend, SOC_SO_REUSEADDR, 1) != DATAGRAM_OK) ||
        (backend->broadcast_requested && set_broadcast(backend) != DATAGRAM_OK) ||
        (port && bind_socket(backend, port) != DATAGRAM_OK)) {
        close_socket(backend);
        return DATAGRAM_PLATFORM_ERROR;
    }
    if (backend->receive_buffer_bytes) {
        set_receive_buffer(backend);
    }
    backend->started = 1;
    return DATAGRAM_OK;
}

static void socket_stop(void *context) {
    SocUdpBackend *backend = static_cast<SocUdpBackend *>(context);
    if (!backend) {
        return;
    }
    close_socket(backend);
    backend->started = 0;
    backend->nonblocking = 0;
}

static int socket_send(void *context, const DatagramEndpoint *destination, const void *payload, u32 length) {
    SocUdpBackend *backend = static_cast<SocUdpBackend *>(context);
    SocAddress address;
    if (!backend || !backend->started || !destination || (length && !payload) ||
        destination->family != backend->family) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (length >= SOC_LARGEST_DATAGRAM) {
        return DATAGRAM_TOO_LARGE;
    }
    SocService *service = static_cast<SocService *>(backend->service);
    u32 size = endpoint_to_address(&address, destination);
    u32 *command = getThreadCommandBuffer();
    command[0] = length < SOC_SMALL_IO_LIMIT ? SOC_SEND_TO_SMALL : SOC_SEND_TO;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = length;
    command[3] = 0;
    command[4] = size;
    command[5] = IPC_Desc_CurProcessId();
    command[6] = 0;
    if (length < SOC_SMALL_IO_LIMIT) {
        command[7] = IPC_Desc_StaticBuffer(length, 2);
        command[8] = reinterpret_cast<u32>(payload);
        command[9] = IPC_Desc_StaticBuffer(size, 1);
        command[10] = reinterpret_cast<u32>(&address);
    } else {
        command[7] = IPC_Desc_StaticBuffer(size, 1);
        command[8] = reinterpret_cast<u32>(&address);
        command[9] = IPC_Desc_Buffer(length, IPC_BUFFER_R);
        command[10] = reinterpret_cast<u32>(payload);
    }
    Result result = send_sync(service->handle, backend);
    if (R_FAILED(result)) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    /* keep EMSGSIZE separate from other failures so the transport can try a smaller packet */
    if (command_value(command) == SOC_EMSGSIZE) {
        return DATAGRAM_TOO_LARGE;
    }
    return command_status(command);
}

static int socket_receive(void *context, DatagramEndpoint *source, void *payload, u32 capacity, u32 *length) {
    SocUdpBackend *backend = static_cast<SocUdpBackend *>(context);
    SocAddress address = {};
    if (length) {
        *length = 0;
    }
    if (!backend || !backend->started || !source || !payload || !capacity) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    SocService *service = static_cast<SocService *>(backend->service);
    u32 *command = getThreadCommandBuffer();
    u32 *static_buffers = getThreadStaticBuffers();
    u32 saved[4] = {static_buffers[0], static_buffers[1], static_buffers[2], static_buffers[3]};
    command[0] = capacity < SOC_SMALL_IO_LIMIT ? SOC_RECV_FROM_SMALL : SOC_RECV_FROM;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = capacity;
    command[3] = 0;
    command[4] = sizeof(address);
    command[5] = IPC_Desc_CurProcessId();
    command[6] = 0;
    if (capacity < SOC_SMALL_IO_LIMIT) {
        static_buffers[0] = IPC_Desc_StaticBuffer(capacity, 0);
        static_buffers[1] = reinterpret_cast<u32>(payload);
        static_buffers[2] = IPC_Desc_StaticBuffer(sizeof(address), 0);
        static_buffers[3] = reinterpret_cast<u32>(&address);
    } else {
        command[7] = IPC_Desc_Buffer(capacity, IPC_BUFFER_W);
        command[8] = reinterpret_cast<u32>(payload);
        static_buffers[0] = IPC_Desc_StaticBuffer(sizeof(address), 0);
        static_buffers[1] = reinterpret_cast<u32>(&address);
    }
    Result result = send_sync(service->handle, backend);
    cp(static_buffers, saved, sizeof(saved));
    if (R_FAILED(result)) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    int status = command_status(command);
    if (status != DATAGRAM_OK) {
        return status;
    }
    s32 received = command_value(command);
    if (received < 0 || address_to_endpoint(&address, source) != DATAGRAM_OK) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    if (length) {
        *length = static_cast<u32>(received);
    }
    return DATAGRAM_OK;
}

static int socket_poll(void *context, u32 timeout_ms) {
    SocUdpBackend *backend = static_cast<SocUdpBackend *>(context);
    if (!backend || !backend->started) {
        return DATAGRAM_NOT_STARTED;
    }
    SocService *service = static_cast<SocService *>(backend->service);
    SocPollDescriptor descriptor = {backend->socket_handle, SOC_POLLIN, 0};
    u32 *command = getThreadCommandBuffer();
    u32 *static_buffers = getThreadStaticBuffers();
    u32 saved[2] = {static_buffers[0], static_buffers[1]};
    command[0] = SOC_POLL;
    command[1] = 1;
    command[2] = timeout_ms > 0x7fffffffu ? 0x7fffffffu : timeout_ms;
    command[3] = IPC_Desc_CurProcessId();
    command[4] = 0;
    command[5] = IPC_Desc_StaticBuffer(sizeof(descriptor), 10);
    command[6] = reinterpret_cast<u32>(&descriptor);
    static_buffers[0] = IPC_Desc_StaticBuffer(sizeof(descriptor), 0);
    static_buffers[1] = reinterpret_cast<u32>(&descriptor);
    Result result = send_sync(service->handle, backend);
    cp(static_buffers, saved, sizeof(saved));
    if (R_FAILED(result) || command_status(command) < 0) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    return descriptor.ready_events ? DATAGRAM_OK : DATAGRAM_WOULD_BLOCK;
}

static const DatagramBackendOps operations = {socket_start, socket_stop, socket_send, socket_receive, socket_poll};

void soc_udp_backend_init(SocUdpBackend *backend, DatagramAddressFamily family) {
    if (!backend) {
        return;
    }
    zero(backend, sizeof(*backend));
    backend->service = &shared_service;
    backend->socket_handle = -1;
    backend->reuse_address = 1;
    backend->family = static_cast<u8>(family);
}

const DatagramBackendOps *soc_udp_backend_ops() {
    return &operations;
}

static void prepare_backends() {
    if (prepared) {
        return;
    }
    soc_udp_backend_init(&locator_v4_socket, DATAGRAM_IPV4);
    soc_udp_backend_init(&locator_v6_socket, DATAGRAM_IPV6);
    datagram_backend_init(&locator_v4_backend, &operations, &locator_v4_socket, SOC_SHARED_PAYLOAD_LIMIT);
    datagram_backend_init(&locator_v6_backend, &operations, &locator_v6_socket, SOC_SHARED_PAYLOAD_LIMIT);
    prepared = 1;
}

DatagramBackend *soc_udp_locator_ipv4_backend() {
    prepare_backends();
    return &locator_v4_backend;
}

DatagramBackend *soc_udp_locator_ipv6_backend() {
    prepare_backends();
    return &locator_v6_backend;
}

static int read_ipv4_info(SocIpInfo *info) {
    if (service_start(&shared_service) != DATAGRAM_OK) {
        return 0;
    }
    zero(info, sizeof(*info));
    u32 *command = getThreadCommandBuffer();
    u32 *static_buffers = getThreadStaticBuffers();
    u32 saved[2] = {static_buffers[0], static_buffers[1]};
    command[0] = SOC_GET_NETWORK_OPTION;
    command[1] = 0xfffeu;
    command[2] = 0x4003u;
    command[3] = sizeof(*info);
    static_buffers[0] = IPC_Desc_StaticBuffer(sizeof(*info), 0);
    static_buffers[1] = reinterpret_cast<u32>(info);
    Result result = send_sync(shared_service.handle, nullptr);
    cp(static_buffers, saved, sizeof(saved));
    return R_SUCCEEDED(result) && static_cast<s32>(command[1]) >= 0 && static_cast<s32>(command[2]) >= 0 &&
           command[3] >= sizeof(*info) && load_be32(info->address) && load_be32(info->netmask);
}

u32 soc_udp_enumerate_ipv4_broadcasts(void *, u32 *addresses, u32 capacity) {
    SocIpInfo info;
    if (!read_ipv4_info(&info)) {
        return 0;
    }
    if (!addresses || !capacity) {
        return 1;
    }
    addresses[0] = load_be32(info.address) | ~load_be32(info.netmask);
    return 1;
}

int soc_udp_local_endpoint(SocUdpBackend *backend, DatagramEndpoint *endpoint) {
    if (!backend || !endpoint || !backend->started || backend->family != DATAGRAM_IPV4) {
        return 0;
    }
    SocAddress address = {};
    u32 *command = getThreadCommandBuffer();
    u32 *static_buffers = getThreadStaticBuffers();
    u32 saved[2] = {static_buffers[0], static_buffers[1]};
    command[0] = SOC_GET_SOCKET_NAME;
    command[1] = static_cast<u32>(backend->socket_handle);
    command[2] = sizeof(address);
    command[3] = IPC_Desc_CurProcessId();
    command[4] = 0;
    static_buffers[0] = IPC_Desc_StaticBuffer(sizeof(address), 0);
    static_buffers[1] = reinterpret_cast<u32>(&address);
    Result result = send_sync(shared_service.handle, nullptr);
    cp(static_buffers, saved, sizeof(saved));
    if (R_FAILED(result) || static_cast<s32>(command[1]) < 0 || static_cast<s32>(command[2]) < 0 ||
        address.family != SOC_AF_INET) {
        return 0;
    }
    u16 port = load_be16(address.port);
    SocIpInfo info;
    if (!port || !read_ipv4_info(&info)) {
        return 0;
    }
    u32 host = load_be32(info.address);
    if (!(host >> 24) || (host >> 24) == 127 || (host >> 24) >= 224) {
        return 0;
    }
    datagram_endpoint_ipv4(endpoint, host, port);
    return 1;
}

static int resolve_hostname_family(const char *hostname, u16 port, s32 family, DatagramEndpoint *endpoint) {
    SocAddressInfo output = {};
    SocAddressInfo hints = {.flags = {},
                            .family = family,
                            .socket_type = {},
                            .protocol = {},
                            .address_length = {},
                            .canonical_name = {},
                            .address = {}};
    u32 length = 0;
    if (!hostname || !*hostname || !port || !endpoint) {
        return 0;
    }
    while (hostname[length] && length < 255u) {
        length++;
    }
    if (!length || hostname[length]) {
        return 0;
    }
    if (service_start(&shared_service) != DATAGRAM_OK) {
        return 0;
    }
    progress_trace("dns", "resolve", hostname, port, 0, 0);
    progress_trace_flush();
    u32 *command = getThreadCommandBuffer();
    u32 *static_buffers = getThreadStaticBuffers();
    u32 saved[2] = {static_buffers[0], static_buffers[1]};
    command[0] = SOC_GET_ADDR_INFO;
    command[1] = length + 1u;
    command[2] = 0;
    command[3] = sizeof(hints);
    command[4] = sizeof(output);
    command[5] = IPC_Desc_StaticBuffer(length + 1u, 5);
    command[6] = reinterpret_cast<u32>(hostname);
    command[7] = IPC_Desc_StaticBuffer(0, 6);
    command[8] = 0;
    command[9] = IPC_Desc_StaticBuffer(sizeof(hints), 7);
    command[10] = reinterpret_cast<u32>(&hints);
    static_buffers[0] = IPC_Desc_StaticBuffer(sizeof(output), 0);
    static_buffers[1] = reinterpret_cast<u32>(&output);
    Result result = send_sync(shared_service.handle, nullptr);
    cp(static_buffers, saved, sizeof(saved));
    if (R_FAILED(result) || static_cast<s32>(command[1]) != 0 || static_cast<s32>(command[2]) != 0 || command[3] == 0 ||
        output.family != family || output.address.family != family) {
        return 0;
    }
    if (family == SOC_AF_INET &&
        (output.address_length < SOC_V4_SIZE || output.address.length < SOC_V4_SIZE)) {
        return 0;
    }
    if (family == SOC_AF_INET6 &&
        (output.address_length < SOC_V6_SIZE || output.address.length < SOC_V6_SIZE)) {
        return 0;
    }
    progress_trace("dns", "resolved", hostname, port, family == SOC_AF_INET6 ? 6 : 4, 0);
    progress_trace_flush();
    if (family == SOC_AF_INET6) {
        datagram_endpoint_ipv6(endpoint, output.address.address, port, load_le32(output.address.scope_id));
    } else {
        datagram_endpoint_ipv4(endpoint, load_be32(output.address.address), port);
    }
    return 1;
}

int soc_resolve_ipv4_hostname(const char *hostname, u16 port, DatagramEndpoint *endpoint) {
    return resolve_hostname_family(hostname, port, SOC_AF_INET, endpoint);
}

int soc_resolve_hostname(const char *hostname, u16 port, DatagramEndpoint *endpoint) {
    return resolve_hostname_family(hostname, port, SOC_AF_INET, endpoint) ||
           resolve_hostname_family(hostname, port, SOC_AF_INET6, endpoint);
}
