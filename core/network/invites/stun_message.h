#ifndef NUMC3DS_STUN_MESSAGE_H
#define NUMC3DS_STUN_MESSAGE_H

#include "../platform/datagram_backend.h"

enum {
    STUN_HEADER_BYTES = 20,
    STUN_TRANSACTION_BYTES = 12,
    STUN_INTEGRITY_BYTES = 20,
    STUN_BINDING = 0x001,
    TURN_ALLOCATE = 0x003,
    TURN_REFRESH = 0x004,
    TURN_SEND = 0x006,
    TURN_DATA = 0x007,
    TURN_CREATE_PERMISSION = 0x008,
    STUN_REQUEST = 0x000,
    STUN_INDICATION = 0x010,
    STUN_SUCCESS = 0x100,
    STUN_ERROR = 0x110,
    STUN_USERNAME = 0x006,
    STUN_MESSAGE_INTEGRITY = 0x008,
    STUN_ERROR_CODE = 0x009,
    TURN_LIFETIME = 0x00d,
    TURN_XOR_PEER_ADDRESS = 0x012,
    TURN_DATA_ATTRIBUTE = 0x013,
    STUN_REALM = 0x014,
    STUN_NONCE = 0x015,
    TURN_XOR_RELAYED_ADDRESS = 0x016,
    TURN_REQUESTED_TRANSPORT = 0x019,
    STUN_XOR_MAPPED_ADDRESS = 0x020,
    STUN_FINGERPRINT = 0x8028
};

struct StunWriter {
    u8 *bytes;
    u32 length;
    u32 capacity;
    int sealed;
};

struct StunMessage {
    const u8 *bytes;
    u32 length;
    u16 type;
};

struct StunAttribute {
    const u8 *bytes;
    u32 length;
    u32 offset;
};

/* writers return zero without extending the message when capacity is insufficient */
int stun_writer_begin(StunWriter *writer, void *bytes, u32 capacity, u16 type,
                      const u8 transaction[STUN_TRANSACTION_BYTES]);
int stun_writer_attribute(StunWriter *writer, u16 type, const void *bytes, u32 length);
int stun_writer_uint(StunWriter *writer, u16 type, u32 value);
int stun_writer_address(StunWriter *writer, u16 type, const DatagramEndpoint *endpoint);
int stun_writer_integrity(StunWriter *writer, const u8 *key, u32 key_length);
int stun_message_parse(StunMessage *message, const void *bytes, u32 length);
int stun_message_transaction(const StunMessage *message, const u8 transaction[STUN_TRANSACTION_BYTES]);
int stun_message_attribute(const StunMessage *message, u16 type, StunAttribute *attribute);
int stun_message_address(const StunMessage *message, u16 type, DatagramEndpoint *endpoint);
int stun_message_integrity(const StunMessage *message, const u8 *key, u32 key_length);
int stun_message_error(const StunMessage *message);
u32 stun_attribute_uint(const StunAttribute *attribute);

#endif
