#include <cstddef>
#include <cstring>
#include "../../core/seams.h"

void *memcpy(void *destination, const void *source, size_t length) {
    reinterpret_cast<void (*)(void *, const void *, size_t)>(SEAM_gstd_fastMemcpy)(destination, source, length);
    return destination;
}

void *memset(void *destination, int value, size_t length) {
    if (static_cast<unsigned char>(value) == 0) {
        reinterpret_cast<void (*)(void *, size_t)>(SEAM_gstd_memset)(destination, length);
        return destination;
    }
    unsigned char *out = static_cast<unsigned char *>(destination);
    for (size_t index = 0; index < length; index++) {
        out[index] = static_cast<unsigned char>(value);
    }
    return destination;
}

void *memmove(void *destination, const void *source, size_t length) {
    unsigned char *out = static_cast<unsigned char *>(destination);
    const unsigned char *in = static_cast<const unsigned char *>(source);
    if (out == in || !length) {
        return destination;
    }
    if (out < in) {
        for (size_t index = 0; index < length; index++) {
            out[index] = in[index];
        }
    } else {
        for (size_t index = length; index; index--) {
            out[index - 1] = in[index - 1];
        }
    }
    return destination;
}

int memcmp(const void *left, const void *right, size_t length) {
    const unsigned char *a = static_cast<const unsigned char *>(left);
    const unsigned char *b = static_cast<const unsigned char *>(right);
    for (size_t index = 0; index < length; index++) {
        if (a[index] != b[index]) {
            return a[index] < b[index] ? -1 : 1;
        }
    }
    return 0;
}

size_t strlen(const char *text) {
    size_t length = 0;
    while (text && text[length]) {
        ++length;
    }
    return length;
}

size_t strnlen(const char *text, size_t maximum) {
    size_t length = 0;
    while (length < maximum && text[length]) {
        ++length;
    }
    return length;
}

int strncmp(const char *left, const char *right, size_t length) {
    for (size_t index = 0; index < length; index++) {
        unsigned char a = static_cast<unsigned char>(left[index]);
        unsigned char b = static_cast<unsigned char>(right[index]);
        if (a != b) {
            return a < b ? -1 : 1;
        }
        if (!a) {
            break;
        }
    }
    return 0;
}

char *strchr(const char *text, int value) {
    for (;;) {
        if (static_cast<unsigned char>(*text) == static_cast<unsigned char>(value)) {
            return const_cast<char *>(text);
        }
        if (!*text++) {
            return nullptr;
        }
    }
}

char *strncpy(char *destination, const char *source, size_t capacity) {
    size_t index = 0;
    while (index < capacity && source[index]) {
        destination[index] = source[index];
        ++index;
    }
    while (index < capacity) {
        destination[index++] = 0;
    }
    return destination;
}
