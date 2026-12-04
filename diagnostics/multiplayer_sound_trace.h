#ifndef NUMC3DS_MULTIPLAYER_SOUND_TRACE_H
#define NUMC3DS_MULTIPLAYER_SOUND_TRACE_H
#include "../core/rt.h"
int multiplayer_sound_trace_install();
void multiplayer_sound_trace_sent(u32 id, const void *packet);
void multiplayer_sound_trace_report();
#endif
