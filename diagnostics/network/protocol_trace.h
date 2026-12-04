#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_PROTOCOL_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_PROTOCOL_TRACE_H

#include "../network_debug.h"

void diagnostic_crafting_data_compat_invalid_protocol_113_recipe(const char *field, u32 value);
void diagnostic_host_packet_writers_roster_skin_unavailable();
void diagnostic_level_settings_writer_world_settings_written();
void diagnostic_protocol_override_packet(u32 id, u32 packet);
void diagnostic_protocol_override_radius_request(u32 radius);
void diagnostic_protocol_override_login_username(const char *name);
void diagnostic_protocol_override_login_payload_rejected();
void diagnostic_protocol_override_login_payload_ready();
void diagnostic_protocol_override_login_packet_write(u32 protocol);
void diagnostic_protocol_override_set_version(u32 value);
void diagnostic_start_game_compat_read_begin(u32 packet, u32 stream);
void diagnostic_start_game_compat_read_complete(u32 game_type, s32 x, s32 y, s32 z, u32 sx, u32 sy, u32 sz, u32 sxw,
                                                u32 syw, u32 szw, u32 dim, u32 gen);
void diagnostic_start_game_compat_handle_begin(u32 handler, u32 packet);
void diagnostic_start_game_compat_handle_original_done();
void diagnostic_start_game_compat_local_player_radius_requested(u32 player, s32 px, s32 py, s32 pz);

#endif
