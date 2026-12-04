#include "protocol/player_list_native.h"
#include "protocol/incoming_packet_budget.h"
#include "invites/invite_connection.h"
#include "../../diagnostics/network/module_trace.h"
#include "network_module.h"
#include "../entity/entity_link_validation.h"
#include "../entity/mob_effect_validation.h"
#include "../../diagnostics/network_debug.h"
#include "protocol/protocol_override.h"
#include "protocol/host_packet_writers.h"
#include "../resourcepack/host_pack_upload.h"
#include "protocol/sound_packets.h"
#include "protocol/resource_pack_compat.h"
#include "protocol/start_game_compat.h"
#include "protocol/crafting_data_compat.h"
#include "protocol/chunk_compat.h"
#include "protocol/item_compat.h"
#include "protocol/inventory_compat.h"
#include "protocol/map_compat.h"
#include "protocol/entity_classification.h"
#include "protocol/entity_metadata.h"
#include "raknet/stock_socket_adapter.h"
#include "raknet/ip_bind_context.h"
#include "session/transport_selector.h"
#include "session/ip_host_service.h"
#include "server/server_login.h"
#include "server/host_pause.h"
#include "session/connection_progress.h"
#include "session/server_transfer.h"
#include "peers/peer_activation.h"
#include "peers/handshake_activation.h"
#include "peers/peer_encryption.h"
#include "invites/invite_session.h"
#include "../../diagnostics/network_performance.h"
#include "../../diagnostics/trade_trace.h"
#include "discovery/discovery_ui.h"
#include "discovery/ip_announcement.h"
#include "platform/wireless_handoff.h"
#include "platform/uds_tripwire.h"
#include "../ui/vanilla/multiplayer_choice_ui.h"

static int network_install_step(const char *name, int result) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_network_module_event(name, result));
    return result;
}

int network_module_install() {
    net_log_set_level(NET_LOG_INFO);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_network_module_begin(static_cast<u32>(net_log_level())));
    int result = network_install_step("mob_effect_validation", mob_effect_validation_install());
    if (result) {
        return result;
    }
    result = network_install_step("entity_link_validation", entity_link_validation_install());
    if (result) {
        return result;
    }
    result = network_install_step("protocol_override", protocol_override_install());
    if (result) {
        return result;
    }
    result = network_install_step("sound_packets", sound_packets_install());
    if (result) {
        return result;
    }
    result = network_install_step("resource_pack_compat", resource_pack_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("player_list_native", player_list_native_install());
    if (result) {
        return result;
    }
    result = network_install_step("start_game_compat", start_game_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("crafting_data_compat", crafting_data_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("chunk_compat", chunk_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("item_compat", item_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("inventory_compat", inventory_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("trade_trace", trade_trace_install());
    if (result) {
        return result;
    }
    result = network_install_step("map_compat", map_compat_install());
    if (result) {
        return result;
    }
    result = network_install_step("entity_metadata", entity_metadata_install());
    if (result) {
        return result;
    }
    result = network_install_step("network_performance", network_performance_install());
    if (result) {
        return result;
    }
    result = network_install_step("entity_classification", entity_classification_install());
    if (result) {
        return result;
    }

    result = network_install_step("ip_bind_context", ip_bind_context_install());
    if (result) {
        return result;
    }
    result = network_install_step("stock_socket_adapter", stock_socket_adapter_install());
    if (result) {
        return result;
    }
    result = network_install_step("transport_selector", transport_selector_install());
    if (result) {
        return result;
    }
    result = network_install_step("ip_host_service", ip_host_service_install());
    if (result) {
        return result;
    }
    result = network_install_step("server_login", server_login_install());
    if (result) {
        return result;
    }
    result = network_install_step("host_pause", host_pause_install());
    if (result) {
        return result;
    }
    result = network_install_step("host_packet_writers", host_packet_writers_install());
    if (result) {
        return result;
    }
    result = network_install_step("wireless_handoff", wireless_handoff_install());
    if (result) {
        return result;
    }
    result = network_install_step("ip_announcement", ip_announcement_install());
    if (result) {
        return result;
    }
    result = network_install_step("connection_progress", connection_progress_install());
    if (result) {
        return result;
    }
    result = network_install_step("server_transfer", server_transfer_install());
    if (result) {
        return result;
    }
    result = network_install_step("peer_activation", peer_activation_install());
    if (result) {
        return result;
    }
    result = network_install_step("handshake_activation", handshake_activation_install());
    if (result) {
        return result;
    }
    result = network_install_step("peer_encryption", peer_encryption_install());
    if (result) {
        return result;
    }
    result = network_install_step("incoming_packet_budget", incoming_packet_budget_install());
    if (result) {
        return result;
    }
    result = network_install_step("host_pack_upload_updates", host_pack_upload_install_updates());
    if (result) {
        return result;
    }
    result = network_install_step("invite_connection", invite_connection_install());
    if (result) {
        return result;
    }
    result = network_install_step("invite_session", invite_session_install());
    if (result) {
        return result;
    }
    result = network_install_step("discovery_ui", discovery_ui_install());
    if (result) {
        return result;
    }
    result = network_install_step("multiplayer_choice_ui", multiplayer_choice_ui_install());
    if (result) {
        return result;
    }
    result = network_install_step("uds_tripwire", uds_tripwire_install());
    if (result) {
        return result;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_network_module_complete());
    return 0;
}
