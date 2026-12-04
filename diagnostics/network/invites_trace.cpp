#include "invites_trace.h"
#include "../../core/network/invites/invite_coordinator.h"
#include "../../core/network/invites/invite_data_worker.h"
#include "../../core/network/invites/invite_session.h"

void diagnostic_invite_receive_overflow(unsigned slot, u32 now_ms) {
    static u32 last_report;
    static u32 dropped;
    dropped++;
    if (static_cast<u32>(now_ms - last_report) < 1000 ||
        !net_log_open(NET_LOG_INFO, "invite", "receive_overflow")) {
        return;
    }
    net_log_dec("slot", slot);
    net_log_dec("dropped", dropped);
    net_log_close();
    dropped = 0;
    last_report = now_ms;
}

void diagnostic_invite_failure(int host, int state, int error, unsigned candidates, unsigned peers, int published) {
    static constexpr const char *reasons[] = {"none", "datagram", "service", "expired", "full", "peer_timeout",
                                             "local_setup", "coordinator_timeout", "relay_credentials",
                                             "relay_timeout", "relay_rejected", "publish", "game_connection"};
    static_assert(sizeof(reasons) / sizeof(*reasons) == INVITE_ERROR_GAME_CONNECTION + 1);
    if (net_log_open(NET_LOG_INFO, "invite", "failure")) {
        net_log_text("role", host ? "host" : "guest");
        net_log_signed("state", state);
        net_log_text("reason", reasons[error]);
        net_log_dec("candidates", candidates);
        net_log_dec("peers", peers);
        net_log_signed("published", published);
        net_log_close();
    }
}

void diagnostic_invite_data_failure(int stage, int datagram, int stun_error, s32 socket_error, u32 socket_operation) {
    static constexpr const char *stages[] = {"none", "socket_setup", "peer_candidates", "relay", "udp_receive",
                                            "udp_send", "udp_poll", "worker"};
    static_assert(sizeof(stages) / sizeof(*stages) == INVITE_DATA_FAILURE_WORKER + 1);
    if (net_log_open(NET_LOG_INFO, "invite", "data_failure")) {
        net_log_text("stage", stages[stage]);
        net_log_signed("datagram", datagram);
        net_log_signed("stun_error", stun_error);
        if (socket_error) {
            net_log_hex("soc_result", static_cast<u32>(socket_error));
            net_log_hex("soc_operation", socket_operation);
        }
        net_log_close();
    }
}

void diagnostic_invite_control(int operation, int finished, int success, unsigned status, int https, int platform,
                               int tls, int https_operation, bool relay_dns_failed) {
    static constexpr const char *operations[] = {"create", "rotate", "join", "host_read", "host_publish",
                                                "guest_read", "guest_publish", "host_relay_credentials",
                                                "guest_relay_credentials", "close", "leave", "host_capacity"};
    static_assert(sizeof(operations) / sizeof(*operations) == INVITE_HOST_CAPACITY + 1);
    if (net_log_open(NET_LOG_INFO, "invite", finished ? "control_complete" : "control_begin")) {
        net_log_text("operation", operations[operation]);
        if (finished) {
            net_log_signed("success", success);
            net_log_dec("status", status);
            net_log_signed("https", https);
            net_log_hex("platform", platform);
            net_log_signed("tls", tls);
            net_log_signed("https_operation", https_operation);
            if (!success && https == HTTPS_OK && status >= 200 && status < 300) {
                net_log_text("failure", relay_dns_failed ? "relay_dns" : "invalid_reply");
            }
        }
        net_log_close();
    }
}

void diagnostic_invite_turn(int state, unsigned attempts, unsigned challenges, unsigned responses, int error_code,
                            int send_error, const DatagramEndpoint *server) {
    static int previous_state = -1;
    static unsigned previous_attempts, previous_challenges, previous_responses;
    static int previous_error_code, previous_send_error;
    if (state == previous_state && attempts == previous_attempts && challenges == previous_challenges &&
        responses == previous_responses && error_code == previous_error_code && send_error == previous_send_error) {
        return;
    }
    if (!net_log_open(NET_LOG_INFO, "invite", "turn")) {
        return;
    }
    previous_state = state;
    previous_attempts = attempts;
    previous_challenges = challenges;
    previous_responses = responses;
    previous_error_code = error_code;
    previous_send_error = send_error;
    net_log_signed("state", state);
    net_log_dec("attempts", attempts);
    net_log_dec("challenges", challenges);
    net_log_dec("responses", responses);
    net_log_signed("stun_error", error_code);
    net_log_signed("send_error", send_error);
    if (server && server->family == DATAGRAM_IPV4) {
        net_log_ipv4("server", server->address_v4, server->port);
    }
    net_log_close();
}

void diagnostic_invite_state(int state, unsigned ready, unsigned relayed, unsigned error) {
    static int previous = -1;
    static unsigned previous_ready, previous_relayed, previous_error;
    if (state == previous && ready == previous_ready && relayed == previous_relayed && error == previous_error) {
        return;
    }
    previous = state;
    previous_ready = ready;
    previous_relayed = relayed;
    previous_error = error;
    if (net_log_open(NET_LOG_INFO, "invite", "state")) {
        net_log_signed("state", state);
        net_log_hex("ready", ready);
        net_log_hex("relayed", relayed);
        net_log_dec("error", error);
        net_log_close();
    }
}
