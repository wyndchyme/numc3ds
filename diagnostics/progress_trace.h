#ifndef NUMC3DS_PROGRESS_TRACE_H
#define NUMC3DS_PROGRESS_TRACE_H
#include "../core/rt.h"

/* complete, bounded records, byte offsets and sizes are decimal, results hex */
void progress_trace(const char *area, const char *step, const char *path, unsigned long long offset,
                    unsigned long long bytes, s32 result);
void progress_trace_flush();
#endif
