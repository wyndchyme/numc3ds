#include "peers_trace.h"

void diagnostic_peer_crypto_failed(u32 outgoing, u32 incoming) {
    if (net_log_open(NET_LOG_INFO, "peer_crypto", "failed")) {
        net_log_dec("outgoing", outgoing);
        net_log_dec("incoming", incoming);
        net_log_close();
    }
}

void diagnostic_handshake_activation_rejected(const char *reason, u32 length) {
    if (net_log_open(NET_LOG_INFO, "handshake", "rejected")) {
        net_log_text("reason", reason);
        net_log_dec("length", length);
        net_log_close();
    }
}
