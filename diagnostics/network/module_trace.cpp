#include "module_trace.h"

void diagnostic_network_module_event(const char *event, s32 result) {
    if (net_log_open(NET_LOG_INFO, "install", event)) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_network_module_begin(u32 level) {
    if (net_log_open(NET_LOG_INFO, "install", "begin")) {
        net_log_dec("level", level);
        net_log_close();
    }
}

void diagnostic_network_module_complete() {
    if (net_log_open(NET_LOG_INFO, "install", "complete")) {
        net_log_close();
    }
}
