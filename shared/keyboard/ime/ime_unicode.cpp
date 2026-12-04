#include "ime_internal.h"
void ime_zero(void *memory, unsigned bytes) {
    unsigned char *p = static_cast<unsigned char *>(memory);
    while (bytes--) {
        *p++ = 0;
    }
}
static unsigned get_unit(NJ_CHAR c) {
    unsigned char *p = reinterpret_cast<unsigned char *>(&c);
    return (static_cast<unsigned>(p[0]) << 8) | p[1];
}
static NJ_CHAR unit(unsigned c) {
    NJ_CHAR v;
    unsigned char *p = reinterpret_cast<unsigned char *>(&v);
    p[0] = static_cast<unsigned char>(c >> 8);
    p[1] = static_cast<unsigned char>(c);
    return v;
}
unsigned ime_units(const NJ_CHAR *text) {
    unsigned n = 0;
    while (text[n]) {
        n++;
    }
    return n;
}
void ime_copy(NJ_CHAR *out, const NJ_CHAR *in, unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        out[i] = in[i];
    }
    out[n] = 0;
}
int ime_equal(const NJ_CHAR *a, const NJ_CHAR *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
int ime_decode(const char *text, unsigned bytes, NJ_CHAR *out) {
    unsigned n = 0;
    unsigned i = 0;
    while (i < bytes) {
        unsigned c = static_cast<unsigned char>(text[i++]);
        unsigned extra;
        unsigned min;
        if (c < 128) {
            extra = 0;
            min = 0;
        } else if (c >= 0xc2 && c <= 0xdf) {
            c &= 31;
            extra = 1;
            min = 128;
        } else if (c >= 0xe0 && c <= 0xef) {
            c &= 15;
            extra = 2;
            min = 2048;
        } else if (c >= 0xf0 && c <= 0xf4) {
            c &= 7;
            extra = 3;
            min = 65536;
        } else {
            return -2;
        }
        if (extra > bytes - i) {
            return -2;
        }
        for (unsigned j = 0; j < extra; j++) {
            unsigned b = static_cast<unsigned char>(text[i++]);
            if ((b & 192) != 128) {
                return -2;
            }
            c = (c << 6) | (b & 63);
        }
        if (!c || c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
            return -2;
        }
        if (n + (c >= 65536 ? 2 : 1) > 50) {
            return -3;
        }
        if (c >= 65536) {
            c -= 65536;
            out[n++] = unit(0xd800 + (c >> 10));
            out[n++] = unit(0xdc00 + (c & 1023));
        } else {
            out[n++] = unit(c);
        }
    }
    out[n] = 0;
    return static_cast<int>(n);
}
int ime_encode(const NJ_CHAR *text, char *out, unsigned capacity) {
    unsigned n = 0;
    for (unsigned i = 0; text[i]; i++) {
        unsigned c = get_unit(text[i]);
        if (c >= 0xd800 && c <= 0xdbff) {
            unsigned low = get_unit(text[++i]);
            if (low < 0xdc00 || low > 0xdfff) {
                return -2;
            }
            c = 65536 + ((c - 0xd800) << 10) + (low - 0xdc00);
        } else if (c >= 0xdc00 && c <= 0xdfff) {
            return -2;
        }
        unsigned need;
        if (c < 128) {
            need = 1;
        } else {
            if (c < 2048) {
                need = 2;
            } else {
                if (c < 65536) {
                    need = 3;
                } else {
                    need = 4;
                }
            }
        }
        if (n + need >= capacity) {
            return -3;
        }
        if (need == 1) {
            out[n++] = static_cast<char>(c);
        } else {
            if (need == 4) {
                out[n++] = static_cast<char>(0xf0 | (c >> 18));
            }
            if (need >= 3) {
                out[n++] = static_cast<char>((need == 3 ? 0xe0 : 0x80) | ((c >> 12) & 63));
            }
            out[n++] = static_cast<char>((need == 2 ? 0xc0 : 0x80) | ((c >> 6) & (need == 2 ? 31 : 63)));
            out[n++] = static_cast<char>(0x80 | (c & 63));
        }
    }
    out[n] = 0;
    return static_cast<int>(n);
}

int ime_boundary(const NJ_CHAR *text, unsigned index) {
    if (!index) {
        return 1;
    }
    unsigned previous = get_unit(text[index - 1]);
    unsigned next = get_unit(text[index]);
    return !(previous >= 0xd800 && previous <= 0xdbff && next >= 0xdc00 && next <= 0xdfff);
}
