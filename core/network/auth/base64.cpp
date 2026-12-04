#include "base64.h"

namespace {

int decode_digit(unsigned char value) {
    if (value >= 'A' && value <= 'Z') {
        return value - 'A';
    }
    if (value >= 'a' && value <= 'z') {
        return value - 'a' + 26;
    }
    if (value >= '0' && value <= '9') {
        return value - '0' + 52;
    }
    if (value == '+') {
        return 62;
    }
    return value == '/' ? 63 : -1;
}

}

int base64_decode(const char *input, u32 length, u8 *output, u32 capacity, u32 *written) {
    if (!input || !output || !written) {
        return 0;
    }
    u32 accumulator = 0;
    unsigned bits = 0;
    *written = 0;
    for (u32 index = 0; index < length; index++) {
        const int digit = decode_digit(static_cast<unsigned char>(input[index]));
        if (digit < 0) {
            break;
        }
        accumulator = (accumulator << 6) | static_cast<u32>(digit);
        bits += 6;
        if (bits >= 8) {
            if (*written == capacity) {
                return 0;
            }
            bits -= 8;
            output[(*written)++] = static_cast<u8>(accumulator >> bits);
        }
    }
    return 1;
}

int base64_encode(const u8 *input, u32 input_length, char *output, u32 output_capacity, u32 *output_length) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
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
        if (out + 4u >= output_capacity) {
            return 0;
        }
        output[out++] = alphabet[a >> 2];
        output[out++] = alphabet[((a & 3u) << 4) | (b >> 4)];
        output[out++] = left > 1u ? alphabet[((b & 15u) << 2) | (c >> 6)] : '=';
        output[out++] = left > 2u ? alphabet[c & 63u] : '=';
    }
    if (out >= output_capacity) {
        return 0;
    }
    output[out] = 0;
    *output_length = out;
    return 1;
}
