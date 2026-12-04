#ifndef NUMC3DS_INVENTORY_RENDER_TIMING_H
#define NUMC3DS_INVENTORY_RENDER_TIMING_H

#include <3ds/types.h>

u32 inventory_render_timing_begin();
u32 inventory_render_timing_mark(u32 started);
void inventory_render_timing_native_done(u32 started);
void inventory_render_timing_end(u32 started, unsigned mask);
int inventory_render_timing_install();

#endif
