#include <atomic>
#include "graphics_memory_trace.h"
#include "network_debug.h"
#include "graphics_allocation_accounting.h"
#include "../core/state.h"

constinit static std::atomic<u32> reported_linear_allocation{};
constinit static u32 last_exhaustion_report_ms{};

enum { EXHAUSTION_REPORT_INTERVAL_MS = 2000 };

void graphics_memory_trace_allocation(unsigned bytes, int alignment, const void *allocation) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    if (allocation && std::atomic_exchange_explicit(&reported_linear_allocation, 1, std::memory_order_relaxed)) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "graphics_memory", allocation ? "linear_allocation" : "exhausted")) {
        net_log_dec("bytes", bytes);
        net_log_signed("alignment", alignment);
        net_log_hex("allocation", reinterpret_cast<u32>(allocation));
        net_log_close();
    }
    if (!allocation) {
        u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        if (now - last_exhaustion_report_ms >= EXHAUSTION_REPORT_INTERVAL_MS) {
            last_exhaustion_report_ms = now;
            graphics_allocation_accounting_report("exhausted");
        }
    }
}
