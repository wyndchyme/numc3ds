#ifndef NUMC3DS_STOCK_SOCKET_ADAPTER_H
#define NUMC3DS_STOCK_SOCKET_ADAPTER_H

#include "../platform/datagram_backend.h"

int stock_socket_adapter_install();
int stock_socket_adapter_set_ip_mode(int enabled);
int stock_socket_adapter_ip_mode();
void stock_socket_adapter_select_remote(const DatagramEndpoint *endpoint);
void stock_socket_adapter_select_invite_remote(const DatagramEndpoint *endpoint);

#endif
