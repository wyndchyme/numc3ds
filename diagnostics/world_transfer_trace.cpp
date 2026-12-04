#include "sd_logger.h"
#include "world_transfer_trace.h"
#include "../core/state.h"

void wt_trace(const char *marker) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (s && s->host.debug_string) {
        s->host.debug_string(marker, 3);
    }
}
void wt_trace_base() {
    if (!sd_logger_enabled()) {
        return;
    }
    char line[10];
    static const char digits[] = "0123456789ABCDEF";
    u32 value = s ? s->host.module_base : 0;
    line[0] = 'B';
    for (unsigned i = 0; i < 8; i++) {
        line[1 + i] = digits[(value >> ((7 - i) * 4)) & 15u];
    }
    line[9] = '\n';
    if (s && s->host.debug_string) {
        s->host.debug_string(line, sizeof(line));
    }
}
