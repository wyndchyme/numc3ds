#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_SESSION_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_SESSION_TRACE_H

#include "../network_debug.h"

void diagnostic_connection_progress_connection_progress(s32 status);
void diagnostic_ip_host_service_ip_start(s32 result, u32 port);
void diagnostic_ip_host_service_begin(s32 result, u32 local_only, u32 shareable, u32 pending_ip);
void diagnostic_transport_selector_endpoint_override(const char *host, u32 port);
void diagnostic_transport_selector_capture(const char *host, u32 port);
void diagnostic_transport_selector_set_kind(const char *kind, s32 result);
void diagnostic_transport_selector_set_kind_3(const char *kind, s32 result);
void diagnostic_transport_selector_host(u32 handler, u32 port, u32 secondary_port, u32 max_connections);
void diagnostic_transport_selector_host_result(s32 result);
void diagnostic_transport_selector_connect_result(s32 result);
void diagnostic_transport_selector_disconnect(u32 instance, u32 caller, const char *kind);
void diagnostic_transport_selector_nh_disconnect(u32 handler, u32 caller);
void diagnostic_transport_selector_set_disconnect_screen(u32 chooser, u32 caller, const void *title,
                                                         const void *message, const void *param, const char *kind);
void diagnostic_transport_selector_install_hook(const char *name, u32 target, s32 result);
void diagnostic_transport_selector_install_done(const char *kind);

void diagnostic_transport_connect(const void *handler, const void *connection, const void *local, unsigned type,
                                  const char *selected);

#endif
