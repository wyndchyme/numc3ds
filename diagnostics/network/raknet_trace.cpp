#include "raknet_trace.h"

/* RakNet abandons MTU probes when send takes over 100 ms, packet diagnostics
   enqueue records without flushing the SD writer on the network thread */
void diagnostic_stock_socket_packet(int sending, const void *packet, u32 length, int result) {
    const u8 *bytes = static_cast<const u8 *>(packet);
    if (result == DATAGRAM_OK && (!bytes || !length || bytes[0] < 5 || bytes[0] >= 0x20)) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "raknet", sending ? "send" : "receive")) {
        if (bytes && length) {
            net_log_dec("id", bytes[0]);
        }
        net_log_dec("bytes", length);
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_invite_handshake(int sending, const DatagramEndpoint *endpoint, const void *packet, u32 length) {
    const u8 *bytes = static_cast<const u8 *>(packet);
    if (!length || bytes[0] < 5 || bytes[0] > 8) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "invite", sending ? "handshake_send" : "handshake_receive")) {
        net_log_ipv4("peer", endpoint->address_v4, endpoint->port);
        net_log_dec("id", bytes[0]);
        net_log_dec("bytes", length);
        if (bytes[0] == 7 && length >= 34) {
            net_log_bytes("client_guid", bytes + length - 8, 8);
        }
        if ((bytes[0] == 6 || bytes[0] == 8) && length >= 25) {
            net_log_bytes("server_guid", bytes + 17, 8);
        }
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_initialize(u32 socket, u32 descriptor, u32 ip_mode) {
    if (net_log_open(NET_LOG_INFO, "socket", "initialize")) {
        net_log_hex("socket", socket);
        net_log_hex("descriptor", descriptor);
        net_log_dec("ip_mode", ip_mode);
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_initialize_without_ip_session() {
    if (net_log_open(NET_LOG_INFO, "socket", "initialize_without_ip_session")) {
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_initialize_without_bind_context() {
    if (net_log_open(NET_LOG_INFO, "socket", "initialize_without_bind_context")) {
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_host_bind_refused_ephemeral() {
    if (net_log_open(NET_LOG_INFO, "socket", "host_bind_refused_ephemeral")) {
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_initialize_ip_failed(u32 port, u32 operation, u32 error) {
    if (net_log_open(NET_LOG_INFO, "socket", "initialize_ip_failed")) {
        net_log_dec("port", port);
        net_log_hex("operation", operation);
        net_log_hex("error", error);
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_initialize_ip_ok(u32 port, u32 socket_count) {
    if (net_log_open(NET_LOG_INFO, "socket", "initialize_ip_ok")) {
        net_log_dec("port", port);
        net_log_dec("socket_count", socket_count);
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_receive_error(s32 result) {
    if (net_log_open(NET_LOG_INFO, "socket", "receive_error")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_release(u32 socket_count) {
    if (net_log_open(NET_LOG_VERBOSE, "socket", "release")) {
        net_log_dec("socket_count", socket_count);
        net_log_close();
    }
}

void diagnostic_stock_socket_adapter_install_done() {
    if (net_log_open(NET_LOG_INFO, "socket", "install_done")) {
        net_log_close();
    }
}

void diagnostic_socket_ip_mode(unsigned enabled, unsigned sockets) {
    if (net_log_open(NET_LOG_INFO, "socket", "set_ip_mode")) {
        net_log_dec("enabled", enabled);
        net_log_dec("socket_count", sockets);
        net_log_dec("ip_mode", enabled);
        net_log_close();
    }
}
