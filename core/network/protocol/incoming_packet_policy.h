#ifndef NUMC3DS_INCOMING_PACKET_POLICY_H
#define NUMC3DS_INCOMING_PACKET_POLICY_H

#include "types.h"

int incoming_packet_allowed(u32 packet_id, int authenticated);

#endif
