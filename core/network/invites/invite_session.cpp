#include "../../util/secure_zero.h"
#include "invite_session.h"
#include "../../../diagnostics/network/invites_trace.h"
#include "invite_control_worker.h"
#include "invite_data_worker.h"
#include "../session/ip_host_service.h"
#include "../auth/identity.h"
#include "../../hook_manager.h"
#include "../../util/string_util.h"

enum { CONNECT_TIMEOUT_MS = 60000, CONTROL_RETRY_MS = 3000 };

struct InviteSession {
    InviteSessionState state;
    InviteSessionError error;
    InviteSessionCredentials credentials;
    InviteControlOperation operation;
    InviteDataStatus data;
    char code[INVITE_CODE_BYTES];
    char nonce[33];
    u8 host;
    u8 control_pending;
    u8 control_failed;
    u8 have_turn;
    u8 published;
    u8 rotate;
    u8 close_sent;
    u8 peers_pending;
    u8 peer_count;
    InvitePeerDescription peers[INVITE_MAX_PEERS];
    InviteCandidate published_candidates[INVITE_MAX_CANDIDATES];
    u8 published_count;
    u8 acknowledged_capacity;
    u8 requested_capacity;
    u32 started_ms;
    u32 next_control_ms;
    u32 code_deadline;
    u32 turn_deadline;
    u32 pending_turn_deadline;
    u32 renew_generation;
    u32 renew_started;
    u8 renew_wait;
};

constinit static InviteSession session{};
constinit static NuMC3DS_Hook update_hook{};

static int elapsed(u32 now, u32 deadline) {
    return static_cast<s32>(now - deadline) >= 0;
}

static u32 deadline(u32 now, u64 expires, u64 server_time) {
    u64 remaining = expires > server_time ? expires - server_time : 0;
    return now + static_cast<u32>(remaining > 86400000 ? 86400000 : remaining);
}

void invite_session_stop() {
    if (session.state == INVITE_IDLE || session.state == INVITE_FAILED || session.state == INVITE_STOPPING) {
        return;
    }
    session.state = INVITE_STOPPING;
    invite_control_worker_cancel();
    invite_data_stop();
}

static void fail(InviteSessionError error) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_invite_failure(session.host, session.state, error, session.data.candidate_count,
                                                    session.peer_count, session.published));
    session.error = error;
    invite_session_stop();
}

int invite_session_game_connection_failed() {
    if (session.host || session.state != INVITE_READY) {
        return 0;
    }
    fail(INVITE_ERROR_GAME_CONNECTION);
    return 1;
}

static InviteSessionError timeout_reason() {
    if (!session.credentials.token[0]) {
        return INVITE_ERROR_COORDINATOR_TIMEOUT;
    }
    if (!session.have_turn) {
        return INVITE_ERROR_RELAY_CREDENTIALS;
    }
    if (!session.data.candidate_count) {
        return INVITE_ERROR_RELAY_TIMEOUT;
    }
    if (!session.published) {
        return INVITE_ERROR_PUBLISH;
    }
    return session.control_failed ? INVITE_ERROR_SERVICE : INVITE_ERROR_TIMEOUT;
}

static int submit(InviteControlOperation operation) {
    InviteControlRequest request;
    zero(&request, sizeof(request));
    request.operation = operation;
    request.session = session.credentials;
    copy_text_checked(request.code, sizeof(request.code), session.code);
    copy_text_checked(request.nonce, sizeof(request.nonce), session.nonce);
    request.capacity = static_cast<u8>(ip_host_service_invite_capacity());
    if (operation == INVITE_HOST_PUBLISH || operation == INVITE_GUEST_PUBLISH) {
        request.candidate_count = session.data.candidate_count;
        cp(request.candidates, session.data.candidates, sizeof(request.candidates));
    }
    int accepted = invite_control_worker_submit(&request);
    if (accepted) {
        session.operation = operation;
        session.control_pending = 1;
        if (operation == INVITE_CREATE || operation == INVITE_HOST_CAPACITY) {
            session.requested_capacity = request.capacity;
        }
        if (operation == INVITE_HOST_PUBLISH || operation == INVITE_GUEST_PUBLISH) {
            session.published = 0;
            session.published_count = request.candidate_count;
            cp(session.published_candidates, request.candidates, sizeof(request.candidates));
        }
    }
    secure_zero(&request, sizeof(request));
    return accepted;
}

static int start(int host, const char *code) {
    if (session.state != INVITE_IDLE && session.state != INVITE_FAILED) {
        return 0;
    }
    secure_zero(&session, sizeof(session));
    session.host = static_cast<u8>(host);
    if (code && invite_code_parse(code, session.code) != INVITE_CODE_VALID) {
        return 0;
    }
    if (!host) {
        u8 nonce[16];
        static const char hex[] = "0123456789abcdef";
        if (!identity_random_bytes(nonce, sizeof(nonce))) {
            session.state = INVITE_FAILED;
            session.error = INVITE_ERROR_PLATFORM;
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_failure(0, INVITE_PREPARING, session.error, 0, 0, 0));
            return 0;
        }
        for (u32 index = 0; index < sizeof(nonce); index++) {
            session.nonce[2 * index] = hex[nonce[index] >> 4];
            session.nonce[2 * index + 1] = hex[nonce[index] & 15];
        }
        secure_zero(nonce, sizeof(nonce));
    }
    session.started_ms = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    session.next_control_ms = session.started_ms;
    session.state = INVITE_PREPARING;
    return 1;
}

int invite_session_host() {
    if (!ip_host_service_invite_capacity()) {
        return 0;
    }
    if (session.host && session.state == INVITE_READY) {
        session.rotate = 1;
        return 1;
    }
    return start(1, nullptr);
}

int invite_session_join(const char *code) {
    char normalized[INVITE_CODE_BYTES];
    if (invite_code_parse(code, normalized) != INVITE_CODE_VALID || ip_host_service_is_host()) {
        return 0;
    }
    return start(0, normalized);
}

static void accept_peers(const InviteControlReply *reply) {
    if (session.host) {
        session.peer_count = reply->peer_count;
        cp(session.peers, reply->peers, sizeof(session.peers));
    } else {
        session.peer_count = 1;
        InvitePeerDescription *peer = &session.peers[0];
        zero(peer, sizeof(*peer));
        cp(peer->id, session.credentials.peer_id, sizeof(peer->id));
        peer->slot = session.credentials.slot;
        cp(peer->packet_key, session.credentials.packet_key, sizeof(peer->packet_key));
        peer->candidate_count = reply->host_candidate_count;
        cp(peer->candidates, reply->host_candidates, sizeof(peer->candidates));
    }
    session.peers_pending = 1;
}

static void consume_reply(int result, const InviteControlReply *reply, u32 now) {
    InviteControlOperation operation = session.operation;
    session.control_failed = result < 0;
    if (result < 0) {
        if (reply->http_status == 404 || reply->http_status == 410) {
            fail(INVITE_ERROR_EXPIRED);
        } else if (reply->http_status == 409) {
            fail(INVITE_ERROR_FULL);
        } else if (reply->http_status == 401 || reply->http_status == 403) {
            fail(operation == INVITE_HOST_TURN || operation == INVITE_GUEST_TURN ? INVITE_ERROR_RELAY_CREDENTIALS
                                                                                : INVITE_ERROR_SERVICE);
        } else {
            session.next_control_ms = now + CONTROL_RETRY_MS;
        }
        return;
    }
    if (operation == INVITE_CREATE || operation == INVITE_JOIN) {
        session.credentials = reply->session;
        session.state = INVITE_CONNECTING;
        if (operation == INVITE_CREATE) {
            session.acknowledged_capacity = session.requested_capacity;
            copy_text_checked(session.code, sizeof(session.code), reply->code);
            session.code_deadline = deadline(now, reply->expires_at, reply->server_time);
        } else {
            accept_peers(reply);
        }
    } else if (operation == INVITE_ROTATE) {
        session.rotate = 0;
        copy_text_checked(session.code, sizeof(session.code), reply->code);
        session.code_deadline = deadline(now, reply->expires_at, reply->server_time);
    } else if (operation == INVITE_HOST_TURN || operation == INVITE_GUEST_TURN) {
        int accepted = session.have_turn ? invite_data_renew(&reply->turn_server, &reply->turn)
                                         : invite_data_start(session.host ? PEER_PACKET_HOST : PEER_PACKET_GUEST,
                                                             &reply->turn_server, &reply->turn);
        if (!accepted) {
            fail(INVITE_ERROR_PLATFORM);
            return;
        }
        u32 expires = deadline(now, reply->turn.expires_at, reply->server_time);
        if (session.have_turn) {
            session.pending_turn_deadline = expires;
            session.renew_generation = session.data.generation + 1;
            session.renew_started = now;
            session.renew_wait = 1;
        } else {
            session.have_turn = 1;
            session.turn_deadline = expires;
        }
    } else {
        accept_peers(reply);
        if (operation == INVITE_HOST_CAPACITY) {
            session.acknowledged_capacity = session.requested_capacity;
        }
        if (operation == INVITE_HOST_PUBLISH || operation == INVITE_GUEST_PUBLISH) {
            session.published = 1;
        }
    }
    session.next_control_ms = operation == INVITE_CREATE || operation == INVITE_JOIN || operation == INVITE_HOST_TURN ||
                                      operation == INVITE_GUEST_TURN
                                  ? now
                                  : now + (session.host                    ? 2000
                                           : session.state == INVITE_READY ? 15000
                                                                           : 1000);
}

static void finish_stop() {
    if (!session.control_pending && session.credentials.token[0] && !session.close_sent) {
        session.close_sent = static_cast<u8>(submit(session.host ? INVITE_CLOSE : INVITE_LEAVE));
        return;
    }
    if (session.control_pending || session.data.state == INVITE_DATA_STOPPING ||
        session.data.state == INVITE_DATA_ACTIVE || session.data.state == INVITE_DATA_STARTING) {
        return;
    }
    InviteSessionError error = session.error;
    secure_zero(&session, sizeof(session));
    session.error = error;
    session.state = error ? INVITE_FAILED : INVITE_IDLE;
}

static int candidates_changed() {
    if (!session.published || session.published_count != session.data.candidate_count) {
        return 1;
    }
    for (u32 index = 0; index < session.data.candidate_count; index++) {
        if (session.published_candidates[index].kind != session.data.candidates[index].kind ||
            !datagram_endpoint_equal(&session.published_candidates[index].endpoint,
                                     &session.data.candidates[index].endpoint)) {
            return 1;
        }
    }
    return 0;
}

static void tick() {
    if (session.state == INVITE_IDLE || session.state == INVITE_FAILED) {
        return;
    }
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    invite_data_status(&session.data);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_invite_state(session.state, session.data.ready_mask,
                                                                session.data.relay_mask, session.error));
    if (session.control_pending) {
        InviteControlReply reply;
        int result = invite_control_worker_poll(&reply);
        if (result) {
            session.control_pending = 0;
            if (session.state == INVITE_STOPPING) {
                if (result > 0 && (session.operation == INVITE_CREATE || session.operation == INVITE_JOIN)) {
                    session.credentials = reply.session;
                }
            } else {
                consume_reply(result, &reply, now);
            }
            secure_zero(&reply, sizeof(reply));
        }
    }
    if (session.state == INVITE_STOPPING) {
        finish_stop();
        return;
    }
    if (session.host && !ip_host_service_is_host()) {
        invite_session_stop();
        return;
    }
    if (session.have_turn && session.data.state == INVITE_DATA_FAILED) {
        if (session.data.failure == INVITE_DATA_FAILURE_RELAY) {
            fail(session.data.relay_error ? INVITE_ERROR_RELAY_REJECTED : INVITE_ERROR_RELAY_TIMEOUT);
        } else {
            fail(session.data.failure == INVITE_DATA_FAILURE_SETUP ? INVITE_ERROR_PLATFORM : INVITE_ERROR_NETWORK);
        }
        return;
    }
    if (session.state != INVITE_READY && static_cast<u32>(now - session.started_ms) >= CONNECT_TIMEOUT_MS) {
        fail(timeout_reason());
        return;
    }
    if (session.peers_pending && invite_data_set_peers(session.peers, session.peer_count)) {
        session.peers_pending = 0;
        secure_zero(session.peers, sizeof(session.peers));
    }
    if (session.renew_wait && session.data.generation == session.renew_generation) {
        session.turn_deadline = session.pending_turn_deadline;
        session.renew_wait = 0;
    } else if (session.renew_wait && !session.data.renewing && static_cast<u32>(now - session.renew_started) >= 5000) {
        session.renew_wait = 0;
        session.next_control_ms = now + CONTROL_RETRY_MS;
    }
    if (session.published && (session.host || (session.data.ready_mask & (1u << (session.credentials.slot - 1))))) {
        session.state = INVITE_READY;
    }
    if (session.control_pending || !elapsed(now, session.next_control_ms)) {
        return;
    }
    if (session.state == INVITE_PREPARING) {
        int prepared = invite_data_prepare();
        if (prepared < 0) {
            fail(INVITE_ERROR_PLATFORM);
        } else if (prepared == DATAGRAM_OK) {
            submit(session.host ? INVITE_CREATE : INVITE_JOIN);
        }
    } else if (!session.have_turn) {
        submit(session.host ? INVITE_HOST_TURN : INVITE_GUEST_TURN);
    } else if (session.host && session.acknowledged_capacity != ip_host_service_invite_capacity()) {
        submit(INVITE_HOST_CAPACITY);
    } else if (session.data.candidate_count && candidates_changed()) {
        submit(session.host ? INVITE_HOST_PUBLISH : INVITE_GUEST_PUBLISH);
    } else if (session.host && session.rotate) {
        submit(INVITE_ROTATE);
    } else if (!session.renew_wait && !session.data.renewing && elapsed(now + 240000, session.turn_deadline)) {
        submit(session.host ? INVITE_HOST_TURN : INVITE_GUEST_TURN);
    } else if (session.published) {
        submit(session.host ? INVITE_HOST_READ : INVITE_GUEST_READ);
    }
}

static void on_update(void *handler) {
    tick();
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(handler);
}

int invite_session_install() {
    return hook_install_layer_pair(&update_hook, SEAM_NetworkHandler_update, on_update, 0xE92D4070u, 0xE1A05000u);
}

InviteSessionState invite_session_state() {
    return session.state;
}

InviteSessionError invite_session_error() {
    return session.error;
}

const char *invite_session_code() {
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    return session.host && (session.state == INVITE_CONNECTING || session.state == INVITE_READY) &&
                   !elapsed(now, session.code_deadline)
               ? session.code
               : "";
}

int invite_session_endpoint(const char *code, DatagramEndpoint *endpoint) {
    char normalized[INVITE_CODE_BYTES];
    if (!endpoint || session.host || session.state != INVITE_READY ||
        invite_code_parse(code, normalized) != INVITE_CODE_VALID || !streq(normalized, session.code)) {
        return 0;
    }
    u32 token = session.data.peer_tokens[session.credentials.slot - 1];
    if (!token || !(session.data.ready_mask & (1u << (session.credentials.slot - 1)))) {
        return 0;
    }
    invite_transport_virtual_endpoint(token, endpoint);
    return 1;
}
