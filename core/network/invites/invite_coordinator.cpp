#include "invite_coordinator.h"
#include "invite_tls_roots.h"
#include "../discovery/server_address.h"
#include "../platform/soc_udp_backend.h"
#include "../../util/native_json.h"

#ifndef NUMC3DS_INVITE_SERVICE_URL
#define NUMC3DS_INVITE_SERVICE_URL "https://numc3ds-invites.numc3ds-cdf7381b.workers.dev"
#endif

struct ControlBuffer {
    u32 body[1024];
    u8 response[1024 + INVITE_MAX_PEERS * 1024];
    char url[256];
};

static int hex_text(const char *text, u32 length) {
    if (!text || text_len(text) != length) {
        return 0;
    }
    for (u32 index = 0; index < length; index++) {
        if (!((text[index] >= '0' && text[index] <= '9') || (text[index] >= 'a' && text[index] <= 'f'))) {
            return 0;
        }
    }
    return 1;
}

static int read_hex(void *object, const char *name, char *output, u32 characters) {
    const char *value = native_json_string(native_json_member(object, name));
    return hex_text(value, characters) && copy_text_checked(output, characters + 1, value);
}

static int read_uint(void *object, const char *name, u32 *output) {
    void *value = native_json_member(object, name);
    s64 number;
    if (!native_json_read_int64(value, &number)) {
        return 0;
    }
    if (number < 0 || static_cast<u64>(number) > 0xffffffffu) {
        return 0;
    }
    *output = static_cast<u32>(number);
    return 1;
}

static int read_time(void *object, const char *name, u64 *output) {
    void *value = native_json_member(object, name);
    s64 time;
    if (!native_json_read_int64(value, &time)) {
        return 0;
    }
    if (time <= 0) {
        return 0;
    }
    *output = static_cast<u64>(time);
    return 1;
}

static int read_expiry(void *object, u64 *output) {
    return read_time(object, "expiresAt", output);
}

static int array_size(void *array, u32 maximum, u32 *size) {
    if (!native_json_is_array(array)) {
        return 0;
    }
    *size = native_json_size(array);
    return *size <= maximum;
}

static int read_candidates(void *object, InvitePeerDescription *peer) {
    void *array = native_json_member(object, "candidates");
    u32 count;
    if (!array_size(array, INVITE_MAX_CANDIDATES, &count)) {
        return 0;
    }
    for (u32 index = 0; index < count; index++) {
        void *value = native_json_index(array, index);
        const char *kind = native_json_string(native_json_member(value, "kind"));
        const char *address = native_json_string(native_json_member(value, "address"));
        u32 port;
        if (!kind || !address || !read_uint(value, "port", &port) || !port || port > 65535 ||
            !server_address_parse(address, static_cast<u16>(port), &peer->candidates[index].endpoint) ||
            peer->candidates[index].endpoint.family != DATAGRAM_IPV4) {
            return 0;
        }
        if (streq(kind, "host")) {
            peer->candidates[index].kind = INVITE_CANDIDATE_HOST;
        } else if (streq(kind, "srflx")) {
            peer->candidates[index].kind = INVITE_CANDIDATE_MAPPED;
        } else if (streq(kind, "relay")) {
            peer->candidates[index].kind = INVITE_CANDIDATE_RELAY;
        } else {
            return 0;
        }
    }
    peer->candidate_count = static_cast<u8>(count);
    return 1;
}

static int read_peer(void *object, InvitePeerDescription *peer) {
    char key[65];
    u32 slot;
    if (!read_hex(object, "id", peer->id, 32) || !read_hex(object, "packetKey", key, 64) ||
        !read_uint(object, "slot", &slot) || !slot || slot > INVITE_MAX_PEERS || !read_candidates(object, peer)) {
        return 0;
    }
    peer->slot = static_cast<u8>(slot);
    for (u32 index = 0; index < sizeof(peer->packet_key); index++) {
        u8 high = key[index * 2];
        u8 low = key[index * 2 + 1];
        high = high <= '9' ? high - '0' : high - 'a' + 10;
        low = low <= '9' ? low - '0' : low - 'a' + 10;
        peer->packet_key[index] = (high << 4) | low;
    }
    return 1;
}

static int read_turn(void *object, InviteTurnCredentials *turn) {
    const char *host = native_json_string(native_json_member(object, "host"));
    const char *username = native_json_string(native_json_member(object, "username"));
    const char *password = native_json_string(native_json_member(object, "credential"));
    u32 port;
    if (!host || !server_address_validate(host) || !username || !password || !read_uint(object, "port", &port) ||
        !port || port > 65535 || !read_expiry(object, &turn->expires_at) ||
        !copy_text_checked(turn->host, sizeof(turn->host), host) ||
        !copy_text_checked(turn->username, sizeof(turn->username), username) ||
        !copy_text_checked(turn->password, sizeof(turn->password), password)) {
        return 0;
    }
    turn->port = static_cast<u16>(port);
    return username[0] && password[0];
}

static int read_reply(InviteControlOperation operation, void *object, InviteControlReply *reply) {
    if (operation == INVITE_HOST_TURN || operation == INVITE_GUEST_TURN) {
        if (!read_turn(object, &reply->turn)) {
            return 0;
        }
        reply->relay_dns_failed = !soc_resolve_ipv4_hostname(reply->turn.host, reply->turn.port, &reply->turn_server);
        return !reply->relay_dns_failed;
    }
    if (operation == INVITE_CREATE || operation == INVITE_ROTATE) {
        const char *code = native_json_string(native_json_member(object, "code"));
        if (invite_code_parse(code, reply->code) != INVITE_CODE_VALID || !read_expiry(object, &reply->expires_at)) {
            return 0;
        }
        return operation == INVITE_ROTATE || (read_hex(object, "room", reply->session.room, 32) &&
                                              read_hex(object, "token", reply->session.token, 64));
    }
    if (!read_hex(object, "room", reply->session.room, 32) || !read_expiry(object, &reply->expires_at)) {
        return 0;
    }
    if (operation == INVITE_JOIN || operation == INVITE_GUEST_READ || operation == INVITE_GUEST_PUBLISH) {
        InvitePeerDescription guest;
        if (!read_hex(object, "token", reply->session.token, 64) || !read_peer(object, &guest)) {
            return 0;
        }
        cp(reply->session.peer_id, guest.id, sizeof(guest.id));
        cp(reply->session.packet_key, guest.packet_key, sizeof(guest.packet_key));
        reply->session.slot = guest.slot;
        reply->host_candidate_count = guest.candidate_count;
        cp(reply->host_candidates, guest.candidates, sizeof(guest.candidates));
        return 1;
    }
    void *array = native_json_member(object, "peers");
    u32 count;
    if (!array_size(array, INVITE_MAX_PEERS, &count)) {
        return 0;
    }
    u32 slots = 0;
    for (u32 index = 0; index < count; index++) {
        if (!read_peer(native_json_index(array, index), &reply->peers[index]) ||
            (slots & (1u << reply->peers[index].slot))) {
            return 0;
        }
        slots |= 1u << reply->peers[index].slot;
    }
    reply->peer_count = static_cast<u8>(count);
    return 1;
}

static int request_path(const InviteControlRequest *request, char *url, u32 capacity, HttpsMethod *method) {
    InviteControlOperation operation = request->operation;
    if (!copy_text_checked(url, capacity, NUMC3DS_INVITE_SERVICE_URL)) {
        return 0;
    }
    *method = HTTPS_POST;
    if (operation == INVITE_CREATE) {
        return request->capacity && request->capacity <= INVITE_MAX_PEERS &&
               append_text_checked(url, capacity, "/v1/rooms");
    }
    if (operation == INVITE_JOIN) {
        char code[INVITE_CODE_BYTES];
        return invite_code_parse(request->code, code) == INVITE_CODE_VALID && hex_text(request->nonce, 32) &&
               append_text_checked(url, capacity, "/v1/invites/") && append_text_checked(url, capacity, code) &&
               append_text_checked(url, capacity, "/join");
    }
    if (!hex_text(request->session.room, 32) || !hex_text(request->session.token, 64) ||
        !append_text_checked(url, capacity, "/v1/rooms/") ||
        !append_text_checked(url, capacity, request->session.room)) {
        return 0;
    }
    switch (operation) {
        case INVITE_ROTATE:
            return append_text_checked(url, capacity, "/invite");
        case INVITE_HOST_TURN:
            return append_text_checked(url, capacity, "/turn");
        case INVITE_HOST_READ:
            *method = HTTPS_GET;
            return append_text_checked(url, capacity, "/host");
        case INVITE_CLOSE:
            *method = HTTPS_DELETE;
            return append_text_checked(url, capacity, "/host");
        case INVITE_HOST_PUBLISH:
            return append_text_checked(url, capacity, "/host");
        case INVITE_HOST_CAPACITY:
            return request->capacity <= INVITE_MAX_PEERS && append_text_checked(url, capacity, "/capacity");
        default:
            break;
    }
    if (!hex_text(request->session.peer_id, 32) || !append_text_checked(url, capacity, "/peers/") ||
        !append_text_checked(url, capacity, request->session.peer_id)) {
        return 0;
    }
    if (operation == INVITE_GUEST_READ) {
        *method = HTTPS_GET;
    } else if (operation == INVITE_LEAVE) {
        *method = HTTPS_DELETE;
    } else if (operation == INVITE_GUEST_TURN) {
        return append_text_checked(url, capacity, "/turn");
    } else if (operation != INVITE_GUEST_PUBLISH) {
        return 0;
    }
    return 1;
}

static int request_body(const InviteControlRequest *request, char *body, u32 capacity) {
    InviteControlOperation operation = request->operation;
    if (operation == INVITE_CREATE || operation == INVITE_HOST_CAPACITY) {
        return copy_text_checked(body, capacity, "{\"capacity\":") &&
               append_u32_checked(body, capacity, request->capacity) && append_text_checked(body, capacity, "}");
    }
    if (operation == INVITE_JOIN) {
        return copy_text_checked(body, capacity, "{\"nonce\":\"") &&
               append_text_checked(body, capacity, request->nonce) && append_text_checked(body, capacity, "\"}");
    }
    if (operation != INVITE_HOST_PUBLISH && operation != INVITE_GUEST_PUBLISH) {
        return copy_text_checked(body, capacity, "{}");
    }
    if (request->candidate_count > INVITE_MAX_CANDIDATES || !copy_text_checked(body, capacity, "{\"candidates\":[")) {
        return 0;
    }
    static const char *const kinds[] = {"host", "srflx", "relay"};
    for (u32 index = 0; index < request->candidate_count; index++) {
        const InviteCandidate *candidate = &request->candidates[index];
        char address[32];
        if (static_cast<u32>(candidate->kind) > INVITE_CANDIDATE_RELAY || candidate->endpoint.family != DATAGRAM_IPV4 ||
            !candidate->endpoint.port || !server_address_format(&candidate->endpoint, address, sizeof(address), 0) ||
            (index && !append_text_checked(body, capacity, ",")) ||
            !append_text_checked(body, capacity, "{\"kind\":\"") ||
            !append_text_checked(body, capacity, kinds[candidate->kind]) ||
            !append_text_checked(body, capacity, "\",\"address\":\"") ||
            !append_text_checked(body, capacity, address) || !append_text_checked(body, capacity, "\",\"port\":") ||
            !append_u32_checked(body, capacity, candidate->endpoint.port) ||
            !append_text_checked(body, capacity, "}")) {
            return 0;
        }
    }
    return append_text_checked(body, capacity, "]}");
}

int invite_coordinator_request(const InviteControlRequest *request, InviteControlReply *reply) {
    if (!request || !reply) {
        return 0;
    }
    zero(reply, sizeof(*reply));
    reply->https_result = HTTPS_INVALID_ARGUMENT;
    ControlBuffer *buffer = static_cast<ControlBuffer *>(s->host.heap_alloc(sizeof(*buffer)));
    if (!buffer) {
        return 0;
    }
    int valid = 0;
    HttpsRequest http = {};
    {
        if (!request_path(request, buffer->url, sizeof(buffer->url), &http.method) ||
            !request_body(request, reinterpret_cast<char *>(buffer->body), sizeof(buffer->body))) {
            goto cleanup;
        }
        http.url = buffer->url;
        http.bearer =
            request->operation == INVITE_CREATE || request->operation == INVITE_JOIN ? nullptr : request->session.token;
        http.body = buffer->body;
        http.body_length = http.method == HTTPS_POST ? text_len(reinterpret_cast<const char *>(buffer->body)) : 0;
        http.timeout_ms = 12000;
        http.cancel = &request->cancel;
        http.roots = invite_tls_roots;
        http.root_count = invite_tls_root_count;
        HttpsResponse response = {.bytes = buffer->response,
                                  .capacity = sizeof(buffer->response),
                                  .length = {},
                                  .status = {},
                                  .platform_error = {},
                                  .tls_error = {},
                                  .operation = {},
                                  .reusable = {}};
        reply->https_result = https_client_request(&http, &response);
        reply->http_status = response.status;
        reply->platform_error = response.platform_error;
        reply->tls_error = response.tls_error;
        reply->https_operation = response.operation;
        if (reply->https_result != HTTPS_OK || response.status < 200 || response.status >= 300) {
            goto cleanup;
        }
        if (request->operation == INVITE_CLOSE || request->operation == INVITE_LEAVE) {
            valid = 1;
            goto cleanup;
        }
        NativeJsonValue object;
        if (!native_json_parse(buffer->response, response.length, &object)) {
            goto cleanup;
        }
        valid = native_json_is_object(&object) && read_time(&object, "serverTime", &reply->server_time) &&
                read_reply(request->operation, &object, reply);
        native_json_release(&object);
    }
cleanup:
    s->host.heap_free(buffer);
    return valid;
}
