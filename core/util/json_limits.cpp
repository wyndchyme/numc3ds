#include "json_limits.h"

enum { JSON_DEPTH_CAPACITY = 64 };

int json_limits_validate(const u8 *bytes, u32 length, u32 max_depth, u32 max_tokens) {
    u8 containers[JSON_DEPTH_CAPACITY];
    u32 depth = 0;
    u32 tokens = 0;
    u32 index = 0;
    if (!bytes || !length || !max_depth || max_depth > JSON_DEPTH_CAPACITY || !max_tokens) {
        return 0;
    }
    while (index < length) {
        u8 byte = bytes[index++];
        if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n' || byte == ':' || byte == ',') {
            continue;
        }
        if (byte == '/' && index < length && bytes[index] == '/') {
            while (index < length && bytes[index] != '\n' && bytes[index] != '\r') {
                index++;
            }
            continue;
        }
        if (byte == '/' && index < length && bytes[index] == '*') {
            index++;
            while (index + 1u < length && !(bytes[index] == '*' && bytes[index + 1u] == '/')) {
                index++;
            }
            if (index + 1u >= length) {
                return 0;
            }
            index += 2u;
            continue;
        }
        if (byte == '}' || byte == ']') {
            if (!depth || containers[depth - 1u] != (byte == '}' ? '{' : '[')) {
                return 0;
            }
            depth--;
            continue;
        }
        if (++tokens > max_tokens) {
            return 0;
        }
        if (byte == '{' || byte == '[') {
            if (depth == max_depth) {
                return 0;
            }
            containers[depth++] = byte;
        } else if (byte == '"') {
            int closed = 0;
            while (index < length) {
                byte = bytes[index++];
                if (byte == '"') {
                    closed = 1;
                    break;
                }
                if (byte < 0x20u) {
                    return 0;
                }
                if (byte == '\\') {
                    if (index == length) {
                        return 0;
                    }
                    index++;
                }
            }
            if (!closed) {
                return 0;
            }
        } else {
            while (index < length) {
                byte = bytes[index];
                if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n' || byte == ',' || byte == ':' ||
                    byte == '[' || byte == ']' || byte == '{' || byte == '}' || byte == '"' || byte == '/') {
                    break;
                }
                index++;
            }
        }
    }
    return !depth && tokens;
}
