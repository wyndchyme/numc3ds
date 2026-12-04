#ifndef NUMC3DS_SECURE_ZERO_H
#define NUMC3DS_SECURE_ZERO_H

#include <stddef.h>

static inline void secure_zero(void *memory, size_t length) {
    volatile unsigned char *bytes = static_cast<volatile unsigned char *>(memory);
    while (length--) {
        *bytes++ = 0;
    }
}

/* compare secrets in time that depends only on length */
static inline int secure_equal(const void *left, const void *right, size_t length) {
    const unsigned char *a = static_cast<const unsigned char *>(left);
    const unsigned char *b = static_cast<const unsigned char *>(right);
    unsigned char difference = 0;
    for (size_t index = 0; index < length; index++) {
        difference |= a[index] ^ b[index];
    }
    return !difference;
}

#endif
