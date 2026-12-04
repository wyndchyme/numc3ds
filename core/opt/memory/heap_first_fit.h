#ifndef NUMC3DS_HEAP_FIRST_FIT_H
#define NUMC3DS_HEAP_FIRST_FIT_H

#include <3ds/types.h>

struct HeapAllocationStats {
    u32 ticks, calls;
};

/* main game heap allocations use first-fit instead of best-fit */
int heap_first_fit_install();
/* main heap allocation count and time since the last call */
HeapAllocationStats heap_first_fit_take_stats();
/* appends the main heap's used-block summary and its largest tracked blocks (with callers) to a log line */
void heap_first_fit_describe(char *line, unsigned capacity, unsigned *length);

#endif
