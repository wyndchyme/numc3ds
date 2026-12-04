#ifndef NUMC3DS_IP_HOST_SERVICE_H
#define NUMC3DS_IP_HOST_SERVICE_H

#include "../../state.h"

using IpHostNetworkHostFn = int (*)(void *, u32, u32, u32);

int ip_host_service_install();
int ip_host_service_begin(void *handler, u32 port, u32 secondary_port, u32 max_connections,
                          IpHostNetworkHostFn original);
void ip_host_service_stop();
int ip_host_service_is_host();
int ip_host_service_set_player_limit(u32 players);
u32 ip_host_service_invite_capacity();
u64 ip_host_service_peer_guid();

#endif
