#include "server_pack_keys.h"

struct ServerPackKey {
    char uuid[SERVER_PACK_ID_BYTES];
    char version[SERVER_PACK_ID_BYTES];
    u8 key[64];
    u32 length;
};

constinit static ServerPackKey keys[SERVER_PACK_LIMIT]{};
constinit static u32 count{};
constinit static u32 strings{};
constinit static int failed{};

void server_pack_keys_begin() {
    zero(keys, sizeof(keys));
    count = 0;
    strings = 0;
    failed = 0;
}

void server_pack_keys_string(const NativeGstdString *value) {
    if (count >= SERVER_PACK_LIMIT || strings >= 2) {
        failed = 1;
        return;
    }
    if (!server_pack_packets_text(value, strings ? keys[count].version : keys[count].uuid, SERVER_PACK_ID_BYTES)) {
        failed = 1;
    }
    strings++;
}

void server_pack_keys_content(const NativeGstdString *value) {
    if (count >= SERVER_PACK_LIMIT || strings != 2) {
        failed = 1;
        return;
    }
    const char *bytes;
    u32 length;
    if (native_string_view(value, &bytes, &length) && length) {
        if (length < 32 || length > sizeof(keys[count].key)) {
            failed = 1;
        } else {
            cp(keys[count].key, bytes, length);
            keys[count].length = length;
        }
    }
    count++;
    strings = 0;
}

int server_pack_keys_finish() {
    return !failed && !strings;
}

int server_pack_keys_apply(ServerPackOffer *offers, u32 offer_count) {
    int success = server_pack_keys_finish() && offer_count == count;
    for (u32 index = 0; success && index < count; index++) {
        ServerPackKey *key = &keys[index];
        if (!streq(key->uuid, offers[index].uuid) || !streq(key->version, offers[index].version)) {
            success = 0;
        } else {
            offers[index].key_length = key->length;
            cp(offers[index].content_key, key->key, key->length);
        }
    }
    zero(keys, sizeof(keys));
    return success;
}
