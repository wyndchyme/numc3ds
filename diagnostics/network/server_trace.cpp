#include "server_trace.h"

void diagnostic_server_login_handshake_ready() {
    if (net_log_open(NET_LOG_INFO, "host", "handshake_ready")) {
        net_log_close();
    }
}
