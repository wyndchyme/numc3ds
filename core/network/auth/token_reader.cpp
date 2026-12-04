#include "token_reader.h"
#include "../../state.h"
#include "../../util/native_json.h"
#include "../../util/json_limits.h"
#include "../protocol/protocol.h"

enum { TOKEN_HEADER_BYTE_LIMIT = 4096, TOKEN_JSON_DEPTH_LIMIT = 32, TOKEN_JSON_TOKEN_LIMIT = 4096 };

static int base64_digit(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+' || c == '-') {
        return 62;
    }
    if (c == '/' || c == '_') {
        return 63;
    }
    return -1;
}

int token_base64_decode(const char *input, u32 length, u8 *output, u32 capacity, u32 *written) {
    u32 accumulator = 0;
    u32 bits = 0;
    u32 count = 0;
    u32 padding = 0;
    if (!input || !output || !written) {
        return 0;
    }
    *written = 0;
    for (u32 i = 0; i < length; i++) {
        if (input[i] == '=') {
            ++padding;
            if (padding > 2u) {
                return 0;
            }
            continue;
        }
        int digit = base64_digit(input[i]);
        if (digit < 0 || padding) {
            return 0;
        }
        accumulator = (accumulator << 6) | static_cast<u32>(digit);
        bits += 6;
        if (bits >= 8u) {
            bits -= 8;
            if (count == capacity) {
                return 0;
            }
            output[count++] = static_cast<u8>(accumulator >> bits);
        }
    }
    if (bits == 6u || (bits && (accumulator & ((1u << bits) - 1u))) ||
        (padding && ((length & 3u) || padding != bits / 2u))) {
        return 0;
    }
    *written = count;
    return 1;
}

int token_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value) {
    u8 reader[0x80];
    if (!value) {
        return 0;
    }
    zero(value, sizeof(*value));
    if (length > MAX_BATCH_BYTES ||
        !json_limits_validate(bytes, length, TOKEN_JSON_DEPTH_LIMIT, TOKEN_JSON_TOKEN_LIMIT)) {
        return 0;
    }
    zero(reader, sizeof(reader));
    reinterpret_cast<void (*)(void *)>(SEAM_TagResourceReader_constructor)(reader);
    int valid = reinterpret_cast<int (*)(void *, const u8 *, const u8 *, void *, int)>(SEAM_TagResourceReader_parse)(
        reader, bytes, bytes + length, value, 1);
    reinterpret_cast<void (*)(void *)>(SEAM_TagResourceReader_destructor)(reader);
    if (!valid || !native_json_is_object(value)) {
        token_json_release(value);
        return 0;
    }
    return 1;
}

void token_json_release(NativeJsonValue *value) {
    reinterpret_cast<void (*)(void *)>(SEAM_Tag_destructByType)(value);
    zero(value, sizeof(*value));
}

void *token_json_member(void *object, const char *name) {
    if (!native_json_is_object(object)) {
        return nullptr;
    }
    return (reinterpret_cast<void *(*)(void *, const char *)>(SEAM_Json_Value_objectMemberCString))(object, name);
}

const char *token_json_string(void *value) {
    return native_json_string(value);
}

static int read_json_segment(const char *encoded, u32 length, u32 limit, NativeJsonValue *value) {
    if (!length || length > limit) {
        return 0;
    }
    u8 *decoded = static_cast<u8 *>(s->host.heap_alloc(length));
    if (!decoded) {
        return 0;
    }
    u32 written;
    int result =
        token_base64_decode(encoded, length, decoded, length, &written) && token_json_parse(decoded, written, value);
    s->host.heap_free(decoded);
    return result;
}

int token_read(WebToken *token, const char *encoded, u32 length) {
    u32 first = 0;
    u32 written;
    zero(token, sizeof(*token));
    if (!encoded || !length || length > MAX_BATCH_BYTES) {
        return 0;
    }
    while (first < length && encoded[first] != '.') {
        ++first;
    }
    u32 second = first + 1u;
    while (second < length && encoded[second] != '.') {
        ++second;
    }
    {
        if (!first || second >= length || second == first + 1u ||
            !read_json_segment(encoded, first, TOKEN_HEADER_BYTE_LIMIT, &token->header) ||
            !read_json_segment(encoded + first + 1u, second - first - 1u, MAX_BATCH_BYTES, &token->payload)) {
            goto invalid;
        }
        const char *algorithm = token_json_string(token_json_member(&token->header, "alg"));
        if (!algorithm || algorithm[0] != 'E' || algorithm[1] != 'S' || algorithm[2] != '3' || algorithm[3] != '8' ||
            algorithm[4] != '4' || algorithm[5] ||
            !token_base64_decode(encoded + second + 1u, length - second - 1u, token->signature,
                                 sizeof(token->signature), &written) ||
            written != sizeof(token->signature)) {
            goto invalid;
        }
        token->encoded = encoded;
        token->signed_length = second;
        return 1;
    }
invalid:
    token_release(token);
    return 0;
}

int token_verify(const WebToken *token, const u8 public_key[P384_PUBLIC_BYTES]) {
    u8 digest[P384_DIGEST_BYTES];
    return token->encoded && p384_sha384(token->encoded, token->signed_length, digest) &&
           p384_verify_sha384(public_key, digest, token->signature);
}

void token_release(WebToken *token) {
    token_json_release(&token->header);
    token_json_release(&token->payload);
    zero(token, sizeof(*token));
}
