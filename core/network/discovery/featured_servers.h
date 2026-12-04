#ifndef NUMC3DS_FEATURED_SERVERS_H
#define NUMC3DS_FEATURED_SERVERS_H

#include "server_repository.h"

inline constexpr u32 featured_server_count = 2;
const ServerEntry *featured_server(u32 index);
const char *featured_server_icon(u32 index);

#endif
