#ifndef NUMC3DS_SERVER_PACK_PACKETS_H
#define NUMC3DS_SERVER_PACK_PACKETS_H

#include "../commands/native_types.h"

enum { SERVER_PACK_LIMIT = 64, SERVER_PACK_ID_BYTES = 64 };

struct ServerPackOffer {
    char uuid[SERVER_PACK_ID_BYTES];
    char version[SERVER_PACK_ID_BYTES];
    u32 size;
    int behavior;
    u8 content_key[64];
    u32 key_length;
};

struct ServerPackNativeVector {
    void *begin;
    void *end;
    void *capacity;
};

struct ServerPackNativeId {
    NativeGstdString uuid;
    NativeGstdString version;
};

int server_pack_packets_offers(const void *packet, ServerPackOffer *offers, u32 *count, int *required);
int server_pack_packets_response(void *handler, u8 status, const ServerPackOffer *offers, u32 count);
int server_pack_packets_request(void *handler, const char *uuid, u32 index);
void *server_pack_packets_copy_stack(const void *packet);
void server_pack_packets_release(void *packet);
int server_pack_packets_text(const NativeGstdString *value, char *text, u32 capacity);
void server_pack_packets_fail(void *handler);

#endif
