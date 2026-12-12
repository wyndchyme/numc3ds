#include "inventory_close_trace.h"

void diagnostic_inventory_close(int window_id, int sent) {
    if (net_log_open(NET_LOG_INFO, "inventory", sent ? "close sent" : "close not sent")) {
        net_log_dec("window", static_cast<u8>(window_id));
        net_log_close();
    }
}
