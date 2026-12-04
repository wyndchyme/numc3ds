#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_RAKNET_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_RAKNET_TRACE_H

#include "../network_debug.h"
#include "../../core/network/platform/datagram_backend.h"
void diagnostic_invite_handshake(int sending, const DatagramEndpoint *endpoint, const void *packet, u32 length);
void diagnostic_stock_socket_packet(int sending, const void *packet, u32 length, int result);

void diagnostic_stock_socket_adapter_initialize(u32 socket, u32 descriptor, u32 ip_mode);
void diagnostic_stock_socket_adapter_initialize_without_ip_session();
void diagnostic_stock_socket_adapter_initialize_without_bind_context();
void diagnostic_stock_socket_adapter_host_bind_refused_ephemeral();
void diagnostic_stock_socket_adapter_initialize_ip_failed(u32 port, u32 operation, u32 error);
void diagnostic_stock_socket_adapter_initialize_ip_ok(u32 port, u32 socket_count);
void diagnostic_stock_socket_adapter_receive_error(s32 result);
void diagnostic_stock_socket_adapter_release(u32 socket_count);
void diagnostic_stock_socket_adapter_install_done();

void diagnostic_socket_ip_mode(unsigned enabled, unsigned sockets);

#endif
