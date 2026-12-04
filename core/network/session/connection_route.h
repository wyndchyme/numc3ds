#ifndef NUMC3DS_CONNECTION_ROUTE_H
#define NUMC3DS_CONNECTION_ROUTE_H

#include "../../rt.h"
#include "../../native_string.h"

struct ConnectionRoute {
    u16 type;
    u16 reserved;
    NativeGstdString host;
    u32 port;
    NativeGstdString strings[4];
    u8 flag;
    u8 padding[3];
};

static_assert(offsetof(ConnectionRoute, host) == 4, "ConnectionRoute.host");
static_assert(offsetof(ConnectionRoute, port) == 8, "ConnectionRoute.port");
static_assert(offsetof(ConnectionRoute, strings) == 12, "ConnectionRoute.strings");
static_assert(offsetof(ConnectionRoute, flag) == 28, "ConnectionRoute.flag");
static_assert(sizeof(ConnectionRoute) == 32, "ConnectionRoute size");

#endif
