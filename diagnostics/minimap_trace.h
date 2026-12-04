#ifndef NUMC3DS_MINIMAP_TRACE_H
#define NUMC3DS_MINIMAP_TRACE_H

void minimap_trace_scope(void *screen, void *level, int active, void *owner_thread);
void minimap_trace_sample(void *data);
void minimap_trace_chunk(void *chunk);
void minimap_trace_reset();

#endif
