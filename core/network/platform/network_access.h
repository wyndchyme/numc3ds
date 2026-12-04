#ifndef NUMC3DS_NETWORK_ACCESS_H
#define NUMC3DS_NETWORK_ACCESS_H
#include "datagram_backend.h"
int network_access_update(u32 now);
void network_access_release();
s32 network_access_error();
const char *network_access_status();
#endif
