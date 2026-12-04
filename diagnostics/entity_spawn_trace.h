#ifndef NUMC3DS_ENTITY_SPAWN_TRACE_H
#define NUMC3DS_ENTITY_SPAWN_TRACE_H

int entity_spawn_trace_install();
void entity_spawn_trace(void *entity, const void *packet, const void *handler) asm("entity_spawn_trace");

#endif
