#include "https_trace.h"
#include "../network_debug.h"

void diagnostic_https_stream_failure(DiagnosticHttpsStreamOperation operation, int socket, int result, int error) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "https", "stream_failed")) {
        net_log_signed("operation", operation);
        net_log_signed("socket", socket);
        net_log_signed("result", result);
        net_log_signed("error", error);
        net_log_close();
    }
}
