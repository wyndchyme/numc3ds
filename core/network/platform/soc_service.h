#ifndef NUMC3DS_SOC_SERVICE_H
#define NUMC3DS_SOC_SERVICE_H

#include <3ds/types.h>

/* soc:U values shared by the datagram and stream sockets */
enum {
    SOC_AF_INET = 2,
    SOC_AF_INET6 = 23,
    SOC_SOCK_STREAM = 1,
    SOC_SOCK_DGRAM = 2,
    SOC_F_SETFL = 4,
    SOC_O_NONBLOCK = 4,
    SOC_POLLIN = 1,
    SOC_POLLOUT = 8,
    SOC_SOL_SOCKET = 0xffff,
    SOC_SO_REUSEADDR = 4,
    SOC_SO_BROADCAST = 0x20,
    SOC_SO_RCVBUF = 0x1002,
    /* negative results are soc:U error indexes, in the order libctru maps them to errno values */
    SOC_AGAIN = -6,
    SOC_ALREADY = -7,
    SOC_IN_PROGRESS = -26,
    SOC_ALREADY_CONNECTED = -30,
    SOC_EMSGSIZE = -35,
    SOC_NO_PROTOCOL_OPTION = -51,
};

/* the process socket service keeps its handle and shared memory, callers borrow the handle and close only the
   sockets they create */
int soc_service_handle(Handle *handle);
int soc_service_resolve_ipv4(const char *hostname, u32 *address);

#endif
