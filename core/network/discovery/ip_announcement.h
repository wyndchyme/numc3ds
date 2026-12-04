#ifndef NUMC3DS_IP_ANNOUNCEMENT_H
#define NUMC3DS_IP_ANNOUNCEMENT_H

#include "../platform/datagram_backend.h"

int ip_announcement_install();
int ip_announcement_reply(DatagramBackend *socket, const DatagramEndpoint *source, const void *packet, u32 length);
void ip_announcement_reset();

#endif
