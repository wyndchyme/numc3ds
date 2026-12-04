#ifndef NUMC3DS_GRAPHICS_STALL_H
#define NUMC3DS_GRAPHICS_STALL_H

#include <3ds/types.h>

struct GraphicsDisplayWait {
    u64 deadline;
    u32 top_vblank;
    u32 bottom_vblank;
};

int graphics_stall_install();
/* returns zero when SD diagnostics are disabled */
unsigned long long graphics_stall_deadline();
GraphicsDisplayWait graphics_stall_begin_display_wait();
void graphics_stall_check_display(const GraphicsDisplayWait &wait);
void graphics_stall_check_submission(unsigned long long deadline);

#endif
