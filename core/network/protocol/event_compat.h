#ifndef NUMC3DS_EVENT_COMPAT_H
#define NUMC3DS_EVENT_COMPAT_H

#include "protocol.h"

int event_compat_can_send(void *handler, void *identifier, u32 packet_id, const void *packet);

#endif
