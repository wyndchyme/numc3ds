#ifndef NUMC3DS_PACK_ARCHIVE_TRACE_H
#define NUMC3DS_PACK_ARCHIVE_TRACE_H
#include "timing.h"
#include "../core/rt.h"
enum { PACK_IO_READ, PACK_IO_CREATE, PACK_IO_OPEN, PACK_IO_WRITE, PACK_IO_CLOSE, PACK_IO_COUNT };
struct PackArchiveTrace {
    u32 milliseconds[PACK_IO_COUNT];
    u32 calls[PACK_IO_COUNT];
    u32 slowest_ms, slowest_operation;
};
void pack_archive_trace_end(PackArchiveTrace *trace, unsigned operation, u32 started);
void pack_archive_trace_report(const PackArchiveTrace *trace, u32 entries);
#endif
