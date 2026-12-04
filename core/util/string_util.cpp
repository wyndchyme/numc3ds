#include "string_util.h"
#include "../rt.h"

void cp(void *d, const void *v, u32 n) {
    __builtin_memcpy(d, v, n);
}

void zero(void *d, u32 n) {
    reinterpret_cast<void (*)(void *, u32)>(SEAM_gstd_memset)(d, n);
}

void copy_text(char *d, const char *text, unsigned max) {
    unsigned n = 0;
    if (text) {
        while (n < max && text[n]) {
            d[n] = text[n];
            n++;
        }
    }
    d[n] = 0;
}

unsigned text_len(const char *t) {
    unsigned n = 0;
    if (t) {
        while (t[n]) {
            n++;
        }
    }
    return n;
}

int copy_text_checked(char *out, unsigned capacity, const char *text) {
    unsigned length = text_len(text);
    if (!out || !text || length >= capacity) {
        return 0;
    }
    cp(out, text, length + 1);
    return 1;
}

int append_text_checked(char *out, unsigned capacity, const char *text) {
    if (!out || !text) {
        return 0;
    }
    unsigned used = text_len(out);
    unsigned length = text_len(text);
    if (used >= capacity || length >= capacity - used) {
        return 0;
    }
    cp(out + used, text, length + 1);
    return 1;
}

int append_u32_checked(char *out, unsigned capacity, u32 value) {
    char digits[11], reversed[10];
    unsigned count = 0;
    unsigned length = 0;
    do {
        reversed[count++] = static_cast<char>('0' + value % 10u);
        value /= 10u;
    } while (value);
    while (count) {
        digits[length++] = reversed[--count];
    }
    digits[length] = 0;
    return append_text_checked(out, capacity, digits);
}

int streq(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int text_compare(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return static_cast<u8>(*a) - static_cast<u8>(*b);
}

int str_case_eq(const char *a, const char *b) {
    if (!a || !b) {
        return a == b;
    }
    while (*a && *b) {
        char ca = *a++;
        char cb = *b++;
        if (ca >= 'A' && ca <= 'Z') {
            ca = static_cast<char>(ca + ('a' - 'A'));
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = static_cast<char>(cb + ('a' - 'A'));
        }
        if (ca != cb) {
            return 0;
        }
    }
    return *a == *b;
}

int text_equal_within(const char *left, const char *right, unsigned capacity) {
    if (!left || !right) {
        return 0;
    }
    for (unsigned index = 0; index < capacity; index++) {
        if (left[index] != right[index]) {
            return 0;
        }
        if (!left[index]) {
            return 1;
        }
    }
    return 0;
}

int text_starts_with(const char *text, const char *prefix) {
    while (*prefix) {
        if (*text++ != *prefix++) {
            return 0;
        }
    }
    return 1;
}

unsigned text_index_of(const char *text, char value) {
    unsigned index = 0;
    while (text[index] && text[index] != value) {
        index++;
    }
    return index;
}

int bytes_equal(const void *left, const void *right, u32 length) {
    const u8 *a = static_cast<const u8 *>(left);
    const u8 *b = static_cast<const u8 *>(right);
    for (u32 index = 0; index < length; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

const char *spaces(const char *p) {
    while (*p == ' ') {
        p++;
    }
    return p;
}

const char *word(const char *p, char *out, unsigned cap) {
    unsigned n = 0;
    p = spaces(p);
    while (*p && *p != ' ') {
        if (n + 1 < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = 0;
    return spaces(p);
}

int append(char *out, unsigned capacity, unsigned *len, const char *text) {
    if (!out || !capacity || !len || *len >= capacity || !text) {
        return 0;
    }
    while (*text && *len < capacity - 1) {
        out[(*len)++] = *text++;
    }
    out[*len] = 0;
    return *text == 0;
}

int append_int(char *out, unsigned capacity, unsigned *len, int value) {
    char reversed_digits[12];
    char number[12];
    unsigned digit_count = 0;
    unsigned length = 0;
    unsigned magnitude = static_cast<unsigned>(value);
    if (value < 0) {
        number[length++] = '-';
        magnitude = 0u - magnitude;
    }
    do {
        reversed_digits[digit_count++] = static_cast<char>('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude && digit_count < sizeof(reversed_digits));
    while (digit_count) {
        number[length++] = reversed_digits[--digit_count];
    }
    number[length] = 0;
    return append(out, capacity, len, number);
}

u32 make_str(u32 *out, const char *t) {
    u32 sc = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(out, t, &sc);
    return *out;
}

void drop_str(u32 *h) {
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(h);
}

void release_obj(void *o) {
    if (o) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(o))[NATIVE_VTBL_DELETE])(o);
    }
}

const char *strip_ns(const char *n) {
    static const char ns[] = "minecraft:";
    unsigned i;
    for (i = 0; ns[i]; i++) {
        if (n[i] != ns[i]) {
            return n;
        }
    }
    return n + i;
}
