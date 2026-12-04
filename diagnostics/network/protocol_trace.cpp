#include "protocol_trace.h"

void diagnostic_crafting_data_compat_invalid_protocol_113_recipe(const char *field, u32 value) {
    if (net_log_open(NET_LOG_INFO, "crafting", "invalid protocol-113 recipe")) {
        net_log_text("field", field);
        net_log_dec("value", value);
        net_log_close();
    }
}

void diagnostic_host_packet_writers_roster_skin_unavailable() {
    if (net_log_open(NET_LOG_INFO, "host", "roster_skin_unavailable")) {
        net_log_close();
    }
}

void diagnostic_level_settings_writer_world_settings_written() {
    if (net_log_open(NET_LOG_INFO, "host", "world_settings_written")) {
        net_log_close();
    }
}

void diagnostic_protocol_override_packet(u32 id, u32 packet) {
    if (net_log_open(NET_LOG_VERBOSE, "send", "packet")) {
        net_log_dec("id", id);
        net_log_hex("packet", packet);
        net_log_close();
    }
}

void diagnostic_protocol_override_radius_request(u32 radius) {
    if (net_log_open(NET_LOG_INFO, "world_join", "radius_request")) {
        net_log_dec("radius", radius);
        net_log_close();
    }
}

void diagnostic_protocol_override_login_username(const char *name) {
    if (net_log_open(NET_LOG_INFO, "send", "login_username")) {
        net_log_text("name", name);
        net_log_close();
    }
}

void diagnostic_protocol_override_login_payload_rejected() {
    if (net_log_open(NET_LOG_INFO, "send", "login_payload_rejected")) {
        net_log_close();
    }
}

void diagnostic_protocol_override_login_payload_ready() {
    if (net_log_open(NET_LOG_INFO, "send", "login_payload_ready")) {
        net_log_close();
    }
}

void diagnostic_protocol_override_login_packet_write(u32 protocol) {
    if (net_log_open(NET_LOG_INFO, "send", "login_packet_write")) {
        net_log_dec("protocol", protocol);
        net_log_close();
    }
}

void diagnostic_protocol_override_set_version(u32 value) {
    if (net_log_open(NET_LOG_INFO, "protocol", "set_version")) {
        net_log_dec("value", value);
        net_log_close();
    }
}

void diagnostic_start_game_compat_read_begin(u32 packet, u32 stream) {
    if (net_log_open(NET_LOG_INFO, "start_game", "read_begin")) {
        net_log_hex("packet", packet);
        net_log_hex("stream", stream);
        net_log_close();
    }
}

void diagnostic_start_game_compat_read_complete(u32 game_type, s32 x, s32 y, s32 z, u32 sx, u32 sy, u32 sz, u32 sxw,
                                                u32 syw, u32 szw, u32 dim, u32 gen) {
    if (net_log_open(NET_LOG_INFO, "start_game", "read_complete")) {
        net_log_dec("game_type", game_type);
        net_log_signed("x", x);
        net_log_signed("y", y);
        net_log_signed("z", z);
        net_log_dec("sx", sx);
        net_log_dec("sy", sy);
        net_log_dec("sz", sz);
        net_log_dec("sxw", sxw);
        net_log_dec("syw", syw);
        net_log_dec("szw", szw);
        net_log_dec("dim", dim);
        net_log_dec("gen", gen);
        net_log_close();
    }
}

void diagnostic_start_game_compat_handle_begin(u32 handler, u32 packet) {
    if (net_log_open(NET_LOG_INFO, "start_game", "handle_begin")) {
        net_log_hex("handler", handler);
        net_log_hex("packet", packet);
        net_log_close();
    }
}

void diagnostic_start_game_compat_handle_original_done() {
    if (net_log_open(NET_LOG_INFO, "start_game", "handle_original_done")) {
        net_log_close();
    }
}

void diagnostic_start_game_compat_local_player_radius_requested(u32 player, s32 px, s32 py, s32 pz) {
    if (net_log_open(NET_LOG_INFO, "start_game", "local_player_radius_requested")) {
        net_log_hex("player", player);
        net_log_signed("px", px);
        net_log_signed("py", py);
        net_log_signed("pz", pz);
        net_log_close();
    }
}
