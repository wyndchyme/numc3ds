#include "../../util/secure_zero.h"
#include "turn_client.h"
#include "../auth/bearssl/inc/bearssl_hash.h"

enum {
    TURN_ALLOCATION_SECONDS = 600,
    TURN_PERMISSION_MS = 300000,
    TURN_KEEPALIVE_MS = 15000,
    TURN_PERMISSION_BATCH = 8,
    TURN_ALTERNATE_AFTER_ATTEMPTS = 4
};

static int due(u32 now, u32 deadline) {
    return static_cast<s32>(now - deadline) >= 0;
}

static int usable_address(const DatagramEndpoint *endpoint) {
    u32 first = endpoint->address_v4 >> 24;
    return endpoint->family == DATAGRAM_IPV4 && endpoint->port && first && first != 127 && first < 224;
}

static int copy_attribute(const StunMessage *message, u16 type, char *output, u32 capacity) {
    StunAttribute attribute;
    if (!stun_message_attribute(message, type, &attribute) || !attribute.length || attribute.length >= capacity) {
        return 0;
    }
    for (u32 index = 0; index < attribute.length; index++) {
        if (!attribute.bytes[index]) {
            return 0;
        }
        output[index] = attribute.bytes[index];
    }
    output[attribute.length] = 0;
    return 1;
}

static void derive_key(TurnClient *client) {
    br_md5_context hash;
    br_md5_init(&hash);
    br_md5_update(&hash, client->username, text_len(client->username));
    br_md5_update(&hash, ":", 1);
    br_md5_update(&hash, client->realm, text_len(client->realm));
    br_md5_update(&hash, ":", 1);
    br_md5_update(&hash, client->password, text_len(client->password));
    br_md5_out(&hash, client->key);
    client->authenticated = 1;
}

static int append_authentication(TurnClient *client, StunWriter *writer) {
    if (!client->authenticated) {
        return 1;
    }
    return stun_writer_attribute(writer, STUN_USERNAME, client->username, text_len(client->username)) &&
           stun_writer_attribute(writer, STUN_REALM, client->realm, text_len(client->realm)) &&
           stun_writer_attribute(writer, STUN_NONCE, client->nonce, text_len(client->nonce)) &&
           stun_writer_integrity(writer, client->key, sizeof(client->key));
}

static int prepare_request(TurnClient *client, u32 now) {
    StunWriter writer;
    if (!client->random(client->random_context, client->transaction, sizeof(client->transaction)) ||
        !stun_writer_begin(&writer, client->request, sizeof(client->request), client->method, client->transaction)) {
        return 0;
    }
    if (client->method == TURN_ALLOCATE && !stun_writer_uint(&writer, TURN_REQUESTED_TRANSPORT, 17u << 24)) {
        return 0;
    }
    if (client->method == TURN_ALLOCATE || client->method == TURN_REFRESH) {
        if (!stun_writer_uint(&writer, TURN_LIFETIME, TURN_ALLOCATION_SECONDS)) {
            return 0;
        }
    }
    if (client->method == TURN_CREATE_PERMISSION) {
        for (u32 index = 0; index < client->requested_count; index++) {
            DatagramEndpoint peer;
            datagram_endpoint_ipv4(&peer, client->requested_addresses[index], 1);
            if (!stun_writer_address(&writer, TURN_XOR_PEER_ADDRESS, &peer)) {
                return 0;
            }
        }
    }
    if (!append_authentication(client, &writer)) {
        return 0;
    }
    client->request_length = writer.length;
    client->request_authenticated = client->authenticated;
    client->attempts = 0;
    client->next_send = now;
    return 1;
}

static void start_request(TurnClient *client, u16 method, u32 now) {
    client->method = method;
    client->challenges = 0;
    if (!prepare_request(client, now)) {
        client->state = TURN_FAILED;
    }
}

int turn_client_init(TurnClient *client, const DatagramEndpoint *server, const char *username, const char *password,
                     TurnRandomBytes random, void *random_context, u32 now_ms) {
    if (!client || !server || !usable_address(server) || !username || !username[0] || !password || !password[0] ||
        !random) {
        return 0;
    }
    zero(client, sizeof(*client));
    if (!copy_text_checked(client->username, sizeof(client->username), username) ||
        !copy_text_checked(client->password, sizeof(client->password), password)) {
        zero(client, sizeof(*client));
        return 0;
    }
    client->server = *server;
    client->random = random;
    client->random_context = random_context;
    client->state = TURN_ALLOCATING;
    start_request(client, TURN_ALLOCATE, now_ms);
    return client->state != TURN_FAILED;
}

int turn_client_set_peers(TurnClient *client, const DatagramEndpoint *peers, u32 count, u32 now_ms) {
    if (!client || count > TURN_MAX_PEER_ADDRESSES || (count && !peers)) {
        return 0;
    }
    TurnPermission updated[TURN_MAX_PEER_ADDRESSES];
    u32 unique = 0;
    for (u32 index = 0; index < count; index++) {
        if (!usable_address(&peers[index])) {
            return 0;
        }
        u32 address = peers[index].address_v4;
        u32 slot = 0;
        while (slot < unique && updated[slot].address != address) {
            slot++;
        }
        if (slot != unique) {
            continue;
        }
        updated[unique] = (TurnPermission){.address = address, .expires_at = {}, .refresh_at = now_ms, .active = {}};
        for (u32 old = 0; old < client->permission_count; old++) {
            if (client->permissions[old].address == address) {
                updated[unique] = client->permissions[old];
                break;
            }
        }
        unique++;
    }
    cp(client->permissions, updated, unique * sizeof(updated[0]));
    client->permission_count = static_cast<u16>(unique);
    return 1;
}

static void send_keepalive(TurnClient *client, DatagramBackend *backend, u32 now) {
    u8 bytes[STUN_HEADER_BYTES], transaction[STUN_TRANSACTION_BYTES];
    StunWriter writer;
    if (!client->random(client->random_context, transaction, sizeof(transaction)) ||
        !stun_writer_begin(&writer, bytes, sizeof(bytes), STUN_BINDING | STUN_INDICATION, transaction)) {
        client->state = TURN_FAILED;
        return;
    }
    int result = datagram_backend_send(backend, &client->server, bytes, sizeof(bytes));
    if (result == DATAGRAM_OK) {
        client->keepalive_at = now + TURN_KEEPALIVE_MS;
    } else if (result != DATAGRAM_WOULD_BLOCK) {
        client->send_error = result;
        client->state = TURN_FAILED;
    }
}

void turn_client_tick(TurnClient *client, DatagramBackend *backend, u32 now_ms) {
    if (!client || !backend || (client->state != TURN_ALLOCATING && client->state != TURN_ACTIVE)) {
        return;
    }
    if (client->state == TURN_ACTIVE && due(now_ms, client->expires_at)) {
        client->state = TURN_FAILED;
        return;
    }
    if (!client->method && due(now_ms, client->refresh_at)) {
        start_request(client, TURN_REFRESH, now_ms);
    }
    if (!client->method) {
        client->requested_count = 0;
        for (u32 index = 0; index < client->permission_count && client->requested_count < TURN_PERMISSION_BATCH;
             index++) {
            if (due(now_ms, client->permissions[index].refresh_at)) {
                client->requested_addresses[client->requested_count++] = client->permissions[index].address;
            }
        }
        if (client->requested_count) {
            start_request(client, TURN_CREATE_PERMISSION, now_ms);
        }
    }
    if (client->state == TURN_FAILED) {
        return;
    }
    if (!client->method) {
        if (due(now_ms, client->keepalive_at)) {
            send_keepalive(client, backend, now_ms);
        }
        return;
    }
    if (!due(now_ms, client->next_send)) {
        return;
    }
    if (client->state == TURN_ALLOCATING && !client->authenticated && !client->responses &&
        client->alternate_port && client->attempts == TURN_ALTERNATE_AFTER_ATTEMPTS) {
        client->server.port = client->alternate_port;
        client->alternate_port = 0;
        start_request(client, TURN_ALLOCATE, now_ms);
        if (client->state == TURN_FAILED) {
            return;
        }
    }
    if (client->attempts == 7) {
        client->state = TURN_FAILED;
        return;
    }
    int result = datagram_backend_send(backend, &client->server, client->request, client->request_length);
    if (result == DATAGRAM_WOULD_BLOCK) {
        client->next_send = now_ms + 10;
    } else if (result == DATAGRAM_OK) {
        u32 delay = 500u << client->attempts;
        client->next_send = now_ms + (delay > 8000 ? 8000 : delay);
        client->keepalive_at = now_ms + TURN_KEEPALIVE_MS;
        client->attempts++;
    } else {
        client->send_error = result;
        client->state = TURN_FAILED;
    }
}

static int permitted(const TurnClient *client, const DatagramEndpoint *peer, u32 now) {
    for (u32 index = 0; index < client->permission_count; index++) {
        const TurnPermission *permission = &client->permissions[index];
        if (permission->address == peer->address_v4 && permission->active && !due(now, permission->expires_at)) {
            return 1;
        }
    }
    return 0;
}

static int process_success(TurnClient *client, const StunMessage *message, u32 now) {
    if (!client->request_authenticated || !stun_message_integrity(message, client->key, sizeof(client->key))) {
        return 0;
    }
    if (client->method == TURN_ALLOCATE || client->method == TURN_REFRESH) {
        StunAttribute lifetime;
        if (!stun_message_attribute(message, TURN_LIFETIME, &lifetime) || lifetime.length != 4) {
            return 0;
        }
        u32 seconds = stun_attribute_uint(&lifetime);
        if (!seconds || seconds > 3600) {
            return 0;
        }
        if (client->method == TURN_ALLOCATE &&
            (!stun_message_address(message, TURN_XOR_RELAYED_ADDRESS, &client->relayed) ||
             !usable_address(&client->relayed) ||
             !stun_message_address(message, STUN_XOR_MAPPED_ADDRESS, &client->mapped) ||
             !usable_address(&client->mapped))) {
            return 0;
        }
        client->expires_at = now + seconds * 1000;
        client->refresh_at = now + seconds * 500;
        client->state = TURN_ACTIVE;
    } else if (client->method == TURN_CREATE_PERMISSION) {
        for (u32 index = 0; index < client->permission_count; index++) {
            TurnPermission *permission = &client->permissions[index];
            for (u32 requested = 0; requested < client->requested_count; requested++) {
                if (permission->address == client->requested_addresses[requested]) {
                    permission->active = 1;
                    permission->expires_at = now + TURN_PERMISSION_MS;
                    permission->refresh_at = now + TURN_PERMISSION_MS / 2;
                    break;
                }
            }
        }
    }
    client->method = 0;
    return 1;
}

static void process_error(TurnClient *client, const StunMessage *message, u32 now) {
    int code = stun_message_error(message);
    if (client->request_authenticated && !stun_message_integrity(message, client->key, sizeof(client->key))) {
        return;
    }
    if ((code == 401 || code == 438) && client->challenges < 3 &&
        copy_attribute(message, STUN_REALM, client->realm, sizeof(client->realm)) &&
        copy_attribute(message, STUN_NONCE, client->nonce, sizeof(client->nonce))) {
        client->challenges++;
        derive_key(client);
        if (prepare_request(client, now)) {
            return;
        }
    }
    client->error_code = code;
    client->state = TURN_FAILED;
}

int turn_client_receive(TurnClient *client, const DatagramEndpoint *source, const void *packet, u32 length, u32 now_ms,
                        DatagramEndpoint *peer, const u8 **payload, u32 *payload_length) {
    if (payload) {
        *payload = nullptr;
    }
    if (payload_length) {
        *payload_length = 0;
    }
    if (!client || !source || !datagram_endpoint_equal(source, &client->server)) {
        return 0;
    }
    StunMessage message;
    if (!stun_message_parse(&message, packet, length)) {
        return 1;
    }
    if (message.type == (TURN_DATA | STUN_INDICATION)) {
        StunAttribute data;
        if (client->state == TURN_ACTIVE && peer && payload && payload_length &&
            stun_message_address(&message, TURN_XOR_PEER_ADDRESS, peer) && usable_address(peer) &&
            permitted(client, peer, now_ms) && stun_message_attribute(&message, TURN_DATA_ATTRIBUTE, &data)) {
            *payload = data.bytes;
            *payload_length = data.length;
        }
        return 1;
    }
    if ((client->state != TURN_ALLOCATING && client->state != TURN_ACTIVE) || !client->method ||
        !stun_message_transaction(&message, client->transaction)) {
        return 1;
    }
    client->responses++;
    if (message.type == (client->method | STUN_SUCCESS)) {
        process_success(client, &message, now_ms);
    } else if (message.type == (client->method | STUN_ERROR)) {
        process_error(client, &message, now_ms);
    }
    return 1;
}

int turn_client_send(TurnClient *client, DatagramBackend *backend, const DatagramEndpoint *peer, const void *payload,
                     u32 length, void *scratch, u32 capacity, u32 now_ms) {
    if (!client || !backend || !peer || !usable_address(peer) || !payload || !length || !scratch) {
        return DATAGRAM_INVALID_ARGUMENT;
    }
    if (client->state != TURN_ACTIVE || !permitted(client, peer, now_ms)) {
        return DATAGRAM_WOULD_BLOCK;
    }
    u8 transaction[STUN_TRANSACTION_BYTES];
    StunWriter writer;
    if (!client->random(client->random_context, transaction, sizeof(transaction))) {
        return DATAGRAM_PLATFORM_ERROR;
    }
    if (!stun_writer_begin(&writer, scratch, capacity, TURN_SEND | STUN_INDICATION, transaction) ||
        !stun_writer_address(&writer, TURN_XOR_PEER_ADDRESS, peer) ||
        !stun_writer_attribute(&writer, TURN_DATA_ATTRIBUTE, payload, length)) {
        return DATAGRAM_TOO_LARGE;
    }
    int result = datagram_backend_send(backend, &client->server, scratch, writer.length);
    if (result == DATAGRAM_OK) {
        client->keepalive_at = now_ms + TURN_KEEPALIVE_MS;
    }
    return result;
}

void turn_client_close(TurnClient *client, DatagramBackend *backend) {
    if (!client) {
        return;
    }
    if (client->state == TURN_ACTIVE &&
        client->random(client->random_context, client->transaction, sizeof(client->transaction))) {
        StunWriter writer;
        if (stun_writer_begin(&writer, client->request, sizeof(client->request), TURN_REFRESH, client->transaction) &&
            stun_writer_uint(&writer, TURN_LIFETIME, 0) && append_authentication(client, &writer)) {
            datagram_backend_send(backend, &client->server, client->request, writer.length);
        }
    }
    secure_zero(client, sizeof(*client));
}
