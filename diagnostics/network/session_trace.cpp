#include "session_trace.h"

void diagnostic_connection_progress_connection_progress(s32 status) {
    if (net_log_open(NET_LOG_INFO, "transport", "connection_progress")) {
        net_log_signed("status", status);
        net_log_close();
    }
}

void diagnostic_ip_host_service_ip_start(s32 result, u32 port) {
    if (net_log_open(NET_LOG_INFO, "host", "ip_start")) {
        net_log_signed("result", result);
        net_log_dec("port", port);
        net_log_close();
    }
}

void diagnostic_ip_host_service_begin(s32 result, u32 local_only, u32 shareable, u32 pending_ip) {
    if (net_log_open(NET_LOG_INFO, "host", "begin")) {
        net_log_signed("result", result);
        net_log_dec("local_only", local_only);
        net_log_dec("shareable", shareable);
        net_log_dec("pending_ip", pending_ip);
        net_log_close();
    }
}

void diagnostic_transport_selector_endpoint_override(const char *host, u32 port) {
    if (net_log_open(NET_LOG_INFO, "transport", "endpoint_override")) {
        net_log_text("host", host);
        net_log_dec("port", port);
        net_log_close();
    }
}

void diagnostic_transport_selector_capture(const char *host, u32 port) {
    if (net_log_open(NET_LOG_VERBOSE, "transport", "capture")) {
        net_log_text("host", host);
        net_log_dec("port", port);
        net_log_close();
    }
}

void diagnostic_transport_selector_set_kind(const char *kind, s32 result) {
    if (net_log_open(NET_LOG_INFO, "transport", "set_kind")) {
        net_log_text("kind", kind);
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_transport_selector_set_kind_3(const char *kind, s32 result) {
    if (net_log_open(NET_LOG_VERBOSE, "transport", "set_kind")) {
        net_log_text("kind", kind);
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_transport_selector_host(u32 handler, u32 port, u32 secondary_port, u32 max_connections) {
    if (net_log_open(NET_LOG_INFO, "transport", "host")) {
        net_log_hex("handler", handler);
        net_log_dec("port", port);
        net_log_dec("secondary_port", secondary_port);
        net_log_dec("max_connections", max_connections);
        net_log_close();
    }
}

void diagnostic_transport_selector_host_result(s32 result) {
    if (net_log_open(NET_LOG_INFO, "transport", "host_result")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_transport_selector_connect_result(s32 result) {
    if (net_log_open(NET_LOG_INFO, "transport", "connect_result")) {
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_transport_selector_disconnect(u32 instance, u32 caller, const char *kind) {
    if (net_log_open(NET_LOG_INFO, "transport", "disconnect")) {
        net_log_hex("instance", instance);
        net_log_hex("caller", caller);
        net_log_text("kind", kind);
        net_log_close();
    }
}

void diagnostic_transport_selector_nh_disconnect(u32 handler, u32 caller) {
    if (net_log_open(NET_LOG_INFO, "transport", "nh_disconnect")) {
        net_log_hex("handler", handler);
        net_log_hex("caller", caller);
        net_log_close();
    }
}

void diagnostic_transport_selector_set_disconnect_screen(u32 chooser, u32 caller, const void *title,
                                                         const void *message, const void *param, const char *kind) {
    if (net_log_open(NET_LOG_INFO, "transport", "set_disconnect_screen")) {
        net_log_hex("chooser", chooser);
        net_log_hex("caller", caller);
        net_log_native_text("title", title);
        net_log_native_text("message", message);
        net_log_native_text("param", param);
        net_log_text("kind", kind);
        net_log_close();
    }
}

void diagnostic_transport_selector_install_hook(const char *name, u32 target, s32 result) {
    if (net_log_open(NET_LOG_INFO, "transport", "install_hook")) {
        net_log_text("name", name);
        net_log_hex("target", target);
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_transport_selector_install_done(const char *kind) {
    if (net_log_open(NET_LOG_INFO, "transport", "install_done")) {
        net_log_text("kind", kind);
        net_log_close();
    }
}

void diagnostic_transport_connect(const void *handler, const void *connection, const void *local, unsigned type,
                                  const char *selected) {
    if (net_log_open(NET_LOG_INFO, "transport", "connect")) {
        net_log_hex("handler", reinterpret_cast<u32>(handler));
        net_log_hex("connection", reinterpret_cast<u32>(connection));
        net_log_hex("local", reinterpret_cast<u32>(local));
        if (local) {
            net_log_dec("local_type", *static_cast<const u16 *>(local));
        }
        if (connection) {
            net_log_dec("type", type);
            net_log_text("select", selected);
        }
        net_log_close();
    }
}
