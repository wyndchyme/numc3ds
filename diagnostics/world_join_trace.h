#ifndef NUMC3DS_WORLD_JOIN_TRACE_H
#define NUMC3DS_WORLD_JOIN_TRACE_H

#include "../core/rt.h"

int world_join_trace_install();
void world_join_trace_begin();
void world_join_trace_receive(u32 packet_id);
void world_join_trace_progress(int status);
void world_join_trace_update(void *handler);
void world_join_trace_upload();
void world_join_trace_datagram_sent(int result);
void world_join_trace_datagram_received();
void world_join_trace_radius_sender(void *handler, void *identifier);
int world_join_trace_chunk_begin(const void *packet);
void world_join_trace_chunk_end(int log_chunk);
void world_join_trace_chunk_sections(u32 wire, u32 retained);

#endif
