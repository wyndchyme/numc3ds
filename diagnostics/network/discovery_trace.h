#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_DISCOVERY_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_DISCOVERY_TRACE_H

#include "../network_debug.h"

void diagnostic_discovery_ui_screen_open(u32 saved);
void diagnostic_discovery_ui_access_wait(s32 state, u32 error);
void diagnostic_discovery_ui_services_started(s32 result, u32 saved);
void diagnostic_discovery_ui_access_lost(u32 error);
void diagnostic_discovery_ui_access_ready();
void diagnostic_discovery_ui_update_failed(s32 result);
void diagnostic_discovery_ui_list_changed(u32 count);
void diagnostic_discovery_ui_row_selected(s32 id, int connection);
void diagnostic_discovery_ui_selection_failed(s32 id);
void diagnostic_discovery_ui_screen_close();
void diagnostic_ip_announcement_pong_failed(s32 result);
void diagnostic_server_locator_server_found(u32 count, const char *name, const char *world, u32 protocol, u32 players,
                                            int saved);
void diagnostic_server_locator_activate(u32 port4, s32 ipv4, u32 port6, s32 ipv6);
void diagnostic_server_locator_find_started(s32 result, u32 saved);
void diagnostic_server_repository_loaded(u32 index, const char *name, const char *address, u32 port);
void diagnostic_server_repository_load_begin();
void diagnostic_server_repository_load_empty();
void diagnostic_server_repository_load_failed(s32 size);
void diagnostic_server_repository_read_failed(u32 expected, u32 read);
void diagnostic_server_repository_load_done(u32 count, u32 rejected, u32 bytes);

#endif
