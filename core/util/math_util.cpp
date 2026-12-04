#include "math_util.h"
#include "string_util.h"
#include "../rt.h"

u32 rng_state = 0x12345678u;

int integer(const char **at, int *out) {
    const char *cursor = spaces(*at);
    unsigned magnitude = 0;
    int negative = 0;
    int has_digits = 0;

    if (*cursor == '-') {
        negative = 1;
        cursor++;
    } else if (*cursor == '+') {
        cursor++;
    }
    unsigned int limit = negative ? 2147483648u : 2147483647u;
    while (*cursor >= '0' && *cursor <= '9') {
        unsigned digit = static_cast<unsigned>(*cursor - '0');
        if (magnitude > limit / 10u || (magnitude == limit / 10u && digit > limit % 10u)) {
            return 0;
        }
        magnitude = magnitude * 10u + digit;
        has_digits = 1;
        cursor++;
    }
    if (!has_digits) {
        return 0;
    }
    /* Subtract after reducing the magnitude so INT_MIN never requires signed negation */
    *out = negative && magnitude ? -static_cast<int>(magnitude - 1u) - 1 : static_cast<int>(magnitude);
    *at = spaces(cursor);
    return 1;
}

int decimal(const char **at, float base, float *out) {
    const char *cursor = spaces(*at);
    double magnitude = 0.0;
    double fraction_place = 0.1;
    int relative = 0;
    int negative = 0;
    int has_digits = 0;

    if (*cursor == '~') {
        relative = 1;
        cursor++;
        if (!(base >= -__FLT_MAX__ && base <= __FLT_MAX__)) {
            return 0;
        }
        if (*cursor == ' ' || !*cursor) {
            *out = base;
            *at = spaces(cursor);
            return 1;
        }
    }
    if (*cursor == '-') {
        negative = 1;
        cursor++;
    } else if (*cursor == '+') {
        cursor++;
    }
    while (*cursor >= '0' && *cursor <= '9') {
        unsigned digit = static_cast<unsigned>(*cursor - '0');
        if (magnitude > (static_cast<double>(__FLT_MAX__) - digit) / 10.0) {
            return 0;
        }
        magnitude = magnitude * 10.0 + digit;
        has_digits = 1;
        cursor++;
    }
    if (*cursor == '.') {
        cursor++;
        while (*cursor >= '0' && *cursor <= '9') {
            magnitude += static_cast<unsigned>(*cursor - '0') * fraction_place;
            fraction_place *= 0.1;
            has_digits = 1;
            cursor++;
        }
    }
    if (!has_digits) {
        return 0;
    }
    double result = negative ? -magnitude : magnitude;
    if (relative) {
        result += base;
    }
    if (!(result >= -static_cast<double>(__FLT_MAX__) && result <= static_cast<double>(__FLT_MAX__))) {
        return 0;
    }
    *out = static_cast<float>(result);
    *at = spaces(cursor);
    return 1;
}

int divide(int value, int divisor) {
    return (reinterpret_cast<SignedDivide>(SEAM_SignedDivide))(value, divisor);
}

int __aeabi_idiv(int num, int den) {
    return divide(num, den);
}

long long __aeabi_idivmod(int num, int den) {
    int q = divide(num, den);
    int r = num - q * den;
    return (static_cast<long long>(r) << 32) | static_cast<unsigned int>(q);
}

unsigned int __aeabi_uidiv(unsigned num, unsigned den) {
    return static_cast<unsigned int>(
        (reinterpret_cast<unsigned long long (*)(unsigned, unsigned)>(SEAM_aeabi_uidivmod))(num, den));
}

unsigned long long __aeabi_uidivmod(unsigned num, unsigned den) {
    return (reinterpret_cast<unsigned long long (*)(unsigned, unsigned)>(SEAM_aeabi_uidivmod))(num, den);
}

u32 rng_next() {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
