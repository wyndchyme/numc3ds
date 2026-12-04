#ifndef NUMC3DS_TOKEN_READER_H
#define NUMC3DS_TOKEN_READER_H

#include "p384.h"
#include "../../commands/native_types.h"

struct WebToken {
    NativeJsonValue header;
    NativeJsonValue payload;
    const char *encoded;
    u32 signed_length;
    u8 signature[P384_SIGNATURE_BYTES];
};

int token_base64_decode(const char *input, u32 length, u8 *output, u32 capacity, u32 *written);
int token_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value);
void token_json_release(NativeJsonValue *value);
void *token_json_member(void *object, const char *name);
const char *token_json_string(void *value);
int token_read(WebToken *token, const char *encoded, u32 length);
int token_verify(const WebToken *token, const u8 public_key[P384_PUBLIC_BYTES]);
void token_release(WebToken *token);

#endif
