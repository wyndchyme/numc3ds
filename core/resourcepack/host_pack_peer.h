#ifndef NUMC3DS_HOST_PACK_PEER_H
#define NUMC3DS_HOST_PACK_PEER_H
#include "host_pack_archives.h"
HostPackFormat host_pack_peer_format();
HostPackFormat host_pack_peer_begin(void *network, void *identifier);
void host_pack_peer_end(HostPackFormat previous);
#endif
