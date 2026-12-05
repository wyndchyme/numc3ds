#include "inventory_reopen_trace.h"

void diagnostic_inventory_reopen(int window_id, int type, int discarded) {
    if (net_log_open(NET_LOG_INFO, "inventory", "reopen")) {
        net_log_dec("window", static_cast<u8>(window_id));
        net_log_dec("type", static_cast<u8>(type));
        net_log_flag("discarded", discarded);
        net_log_close();
    }
}
