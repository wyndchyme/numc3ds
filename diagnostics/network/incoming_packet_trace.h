#ifndef NUMC3DS_DIAGNOSTIC_INCOMING_PACKET_TRACE_H
#define NUMC3DS_DIAGNOSTIC_INCOMING_PACKET_TRACE_H

#include "../../core/native_string.h"

struct IncomingPacketTrace {
    u64 started;
    u32 id;
    u32 bytes;
};

void diagnostic_incoming_packet_begin(IncomingPacketTrace *trace, const NativeGstdString *packet);
void diagnostic_incoming_packet_end(IncomingPacketTrace *trace);

#endif
