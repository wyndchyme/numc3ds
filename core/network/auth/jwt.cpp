#include "jwt.h"

static int base64url_encode(const u8 *input, u32 input_length, char *output, u32 output_capacity, u32 *output_length) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    u32 in = 0;
    u32 out = 0;
    if (!input || !output || !output_length) {
        return 0;
    }
    while (in < input_length) {
        u32 left = input_length - in;
        u32 a = input[in++];
        u32 b = left > 1u ? input[in++] : 0u;
        u32 c = left > 2u ? input[in++] : 0u;
        if (out + 4u > output_capacity) {
            return 0;
        }
        output[out++] = alphabet[a >> 2];
        output[out++] = alphabet[((a & 3u) << 4) | (b >> 4)];
        if (left > 1u) {
            output[out++] = alphabet[((b & 15u) << 2) | (c >> 6)];
        }
        if (left > 2u) {
            output[out++] = alphabet[c & 63u];
        }
    }
    *output_length = out;
    return 1;
}

int jwt_es384(const Identity *identity, const char *payload, u32 payload_length, char *output, u32 capacity,
              u32 *output_length) {
    static const char prefix[] = "{\"alg\":\"ES384\",\"x5u\":\"";
    static const char suffix[] = "\"}";
    char header[256];
    u8 digest[P384_DIGEST_BYTES];
    u8 signature[P384_SIGNATURE_BYTES];
    u32 header_raw_length = 0;
    if (!identity || !payload || !output || !output_length) {
        return 0;
    }
    if (identity->public_key_pem_length > sizeof(header) - sizeof(prefix) - sizeof(suffix)) {
        return 0;
    }
    for (u32 index = 0; prefix[index]; index++) {
        header[header_raw_length++] = prefix[index];
    }
    for (u32 index = 0; index < identity->public_key_pem_length; index++) {
        header[header_raw_length++] = identity->public_key_pem[index];
    }
    for (u32 index = 0; suffix[index]; index++) {
        header[header_raw_length++] = suffix[index];
    }
    u32 header_length;
    if (!base64url_encode(reinterpret_cast<const u8 *>(header), header_raw_length, output, capacity, &header_length)) {
        return 0;
    }
    if (header_length >= capacity) {
        return 0;
    }
    output[header_length++] = '.';
    u32 encoded_payload_length;
    if (!base64url_encode(reinterpret_cast<const u8 *>(payload), payload_length, output + header_length,
                          capacity - header_length, &encoded_payload_length)) {
        return 0;
    }
    u32 message_length = header_length + encoded_payload_length;
    if (message_length >= capacity || !p384_sha384(output, message_length, digest) ||
        !p384_sign_sha384(identity->private_key, digest, signature)) {
        return 0;
    }
    output[message_length++] = '.';
    u32 encoded_signature_length;
    if (!base64url_encode(signature, sizeof(signature), output + message_length, capacity - message_length,
                          &encoded_signature_length)) {
        return 0;
    }
    message_length += encoded_signature_length;
    if (message_length >= capacity) {
        return 0;
    }
    output[message_length] = 0;
    *output_length = message_length;
    return 1;
}
