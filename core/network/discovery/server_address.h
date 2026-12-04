#ifndef NUMC3DS_SERVER_ADDRESS_H
#define NUMC3DS_SERVER_ADDRESS_H

#include "../platform/datagram_backend.h"

int server_address_parse(const char *text, u16 port, DatagramEndpoint *endpoint);
int server_address_validate(const char *text);
int server_address_lookup_cached(const char *text, u16 port, DatagramEndpoint *endpoint);
int server_address_request(const char *text, u16 port, u32 now_ms, DatagramEndpoint *endpoint);
int server_address_resolve(const char *text, u16 port, DatagramEndpoint *endpoint);
int server_address_format(const DatagramEndpoint *endpoint, char *output, u32 capacity, int include_port);

#endif
