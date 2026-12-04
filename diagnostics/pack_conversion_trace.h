#ifndef NUMC3DS_PACK_CONVERSION_TRACE_H
#define NUMC3DS_PACK_CONVERSION_TRACE_H
#include "timing.h"
#include <atomic>
#include "../core/rt.h"
enum { PACK_CONVERT_READ, PACK_CONVERT_DECODE, PACK_CONVERT_WRITE, PACK_CONVERT_PHASES };
struct PackConversionTrace {
    std::atomic<u32> milliseconds[PACK_CONVERT_PHASES];
    std::atomic<u32> calls[PACK_CONVERT_PHASES];
};
void pack_conversion_trace_end(PackConversionTrace *trace, unsigned phase, u32 started);
void pack_conversion_trace_report(const PackConversionTrace *trace);
#endif
