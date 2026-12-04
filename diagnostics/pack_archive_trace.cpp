#include "sd_logger.h"
#include "pack_archive_trace.h"
#include "network_debug.h"
#include "../core/seams.h"


void pack_archive_trace_end(PackArchiveTrace *trace, unsigned operation, u32 started) {
    if (!sd_logger_enabled()) {
        return;
    }
    u32 elapsed = diagnostic_clock_milliseconds() - started;
    trace->milliseconds[operation] += elapsed;
    trace->calls[operation]++;
    if (elapsed > trace->slowest_ms) {
        trace->slowest_ms = elapsed;
        trace->slowest_operation = operation;
    }
}

void pack_archive_trace_report(const PackArchiveTrace *trace, u32 entries) {
    if (!sd_logger_enabled()) {
        return;
    }
    static const char *const names[] = {"read_ms", "create_ms", "open_ms", "write_ms", "close_ms"};
    if (net_log_open(NET_LOG_INFO, "resource_pack", "extract_timing")) {
        net_log_dec("entries", entries);
        for (unsigned i = 0; i < PACK_IO_COUNT; i++) {
            net_log_dec(names[i], trace->milliseconds[i]);
        }
        net_log_dec("slowest_op", trace->slowest_operation);
        net_log_dec("slowest_ms", trace->slowest_ms);
        net_log_close();
    }
}
