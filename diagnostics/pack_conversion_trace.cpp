#include <atomic>
#include "sd_logger.h"
#include "pack_conversion_trace.h"
#include "network_debug.h"
#include "../core/seams.h"
void pack_conversion_trace_end(PackConversionTrace *trace, unsigned phase, u32 started) {
    if (!sd_logger_enabled()) {
        return;
    }
    std::atomic_fetch_add(&trace->milliseconds[phase], diagnostic_clock_milliseconds() - started);
    std::atomic_fetch_add(&trace->calls[phase], 1);
}
void pack_conversion_trace_report(const PackConversionTrace *trace) {
    if (!sd_logger_enabled()) {
        return;
    }
    static const char *const names[] = {"read_work_ms", "decode_work_ms", "tile_and_write_work_ms"};
    if (net_log_open(NET_LOG_INFO, "resource_pack", "conversion_timing")) {
        net_log_dec("textures", trace->calls[PACK_CONVERT_DECODE]);
        for (u32 i = 0; i < PACK_CONVERT_PHASES; i++) {
            net_log_dec(names[i], trace->milliseconds[i]);
        }
        net_log_close();
    }
}
