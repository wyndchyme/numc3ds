#ifndef NUMC3DS_CONNECTION_REQUEST_H
#define NUMC3DS_CONNECTION_REQUEST_H

#include "../protocol/protocol.h"
#include "../protocol/wire.h"

struct ConnectionRequestView {
    const u8 *certificate;
    u32 certificate_length;
    const u8 *web_token;
    u32 web_token_length;
};

int connection_request_encode(const ConnectionRequestView *request, void *output, u32 capacity, u32 *length);
int connection_request_decode(const void *payload, u32 length, ConnectionRequestView *request);

#endif
