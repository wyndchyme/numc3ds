#include "../../util/secure_zero.h"
#include "../protocol/byte_order.h"
#include "peer_packet.h"
#include "invite_types.h"

void peer_packet_clear(PeerPacketAuth *auth) {
    if (auth) {
        secure_zero(auth, sizeof(*auth));
    }
}

int peer_packet_init(PeerPacketAuth *auth, const u8 key[PEER_PACKET_KEY_BYTES], u8 role, u8 slot) {
    if (!auth || !key || (role != PEER_PACKET_HOST && role != PEER_PACKET_GUEST) || !slot || slot > INVITE_MAX_PEERS) {
        return 0;
    }
    peer_packet_clear(auth);
    br_hmac_key_init(&auth->key, &br_sha256_vtable, key, PEER_PACKET_KEY_BYTES);
    auth->role = role;
    auth->slot = slot;
    return 1;
}

static int valid_type(u8 type, u32 length) {
    if (type == PEER_PACKET_PROBE || type == PEER_PACKET_PROBE_REPLY) {
        return length == sizeof(u64);
    }
    return type == PEER_PACKET_DATA && length > 0 && length <= PEER_PACKET_PAYLOAD_LIMIT;
}

static void authenticate(const PeerPacketAuth *auth, const void *packet, u32 length, u8 tag[PEER_PACKET_TAG_BYTES]) {
    br_hmac_context context;
    br_hmac_init(&context, &auth->key, PEER_PACKET_TAG_BYTES);
    br_hmac_update(&context, packet, length);
    br_hmac_out(&context, tag);
}

int peer_packet_seal(PeerPacketAuth *auth, u8 type, const void *payload, u32 length, void *output, u32 capacity,
                     u32 *written) {
    if (written) {
        *written = 0;
    }
    if (!auth || !auth->role || !payload || !output || !written || !valid_type(type, length) ||
        capacity < PEER_PACKET_HEADER_BYTES + PEER_PACKET_TAG_BYTES ||
        length > capacity - PEER_PACKET_HEADER_BYTES - PEER_PACKET_TAG_BYTES || auth->sent == ~static_cast<u64>(0)) {
        return 0;
    }
    u8 *bytes = static_cast<u8 *>(output);
    u64 sequence = auth->sent + 1;
    bytes[0] = 'N';
    bytes[1] = 'P';
    bytes[2] = '2';
    bytes[3] = 'P';
    bytes[4] = PEER_PACKET_VERSION;
    bytes[5] = type;
    bytes[6] = auth->role;
    bytes[7] = auth->slot;
    store_be64(bytes + 8, sequence);
    u8 *body = bytes + PEER_PACKET_HEADER_BYTES;
    cp(body, payload, length);
    authenticate(auth, bytes, PEER_PACKET_HEADER_BYTES + length, body + length);
    auth->sent = sequence;
    *written = PEER_PACKET_HEADER_BYTES + length + PEER_PACKET_TAG_BYTES;
    return 1;
}

static int replayed(const PeerPacketAuth *auth, u64 sequence) {
    if (sequence > auth->received) {
        return 0;
    }
    u64 age = auth->received - sequence;
    return age >= 64 || ((auth->replay_window >> age) & 1);
}

static void accept_sequence(PeerPacketAuth *auth, u64 sequence) {
    if (sequence > auth->received) {
        u64 distance = sequence - auth->received;
        auth->replay_window = distance >= 64 ? 1 : (auth->replay_window << distance) | 1;
        auth->received = sequence;
    } else {
        auth->replay_window |= static_cast<u64>(1) << (auth->received - sequence);
    }
}

int peer_packet_open(PeerPacketAuth *auth, const void *packet, u32 length, u8 *type, void *output, u32 capacity,
                     u32 *written) {
    if (written) {
        *written = 0;
    }
    if (!auth || !auth->role || !packet || !output || !type || !written ||
        length < PEER_PACKET_HEADER_BYTES + PEER_PACKET_TAG_BYTES || length > PEER_PACKET_WIRE_LIMIT) {
        return 0;
    }
    const u8 *bytes = static_cast<const u8 *>(packet);
    u32 body_length = length - PEER_PACKET_HEADER_BYTES - PEER_PACKET_TAG_BYTES;
    u8 remote_role = auth->role == PEER_PACKET_HOST ? PEER_PACKET_GUEST : PEER_PACKET_HOST;
    if (bytes[0] != 'N' || bytes[1] != 'P' || bytes[2] != '2' || bytes[3] != 'P' || bytes[4] != PEER_PACKET_VERSION ||
        bytes[6] != remote_role || bytes[7] != auth->slot || !valid_type(bytes[5], body_length) ||
        capacity < body_length) {
        return 0;
    }
    u64 sequence = load_be64(bytes + 8);
    if (!sequence || replayed(auth, sequence)) {
        return 0;
    }
    u8 tag[PEER_PACKET_TAG_BYTES];
    authenticate(auth, bytes, length - PEER_PACKET_TAG_BYTES, tag);
    if (!secure_equal(tag, bytes + length - PEER_PACKET_TAG_BYTES, sizeof(tag))) {
        return 0;
    }
    cp(output, bytes + PEER_PACKET_HEADER_BYTES, body_length);
    accept_sequence(auth, sequence);
    *type = bytes[5];
    *written = body_length;
    return 1;
}
