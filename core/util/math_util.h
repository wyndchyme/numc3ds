#ifndef NUMC3DS_MATH_UTIL_H
#define NUMC3DS_MATH_UTIL_H

#include <3ds/types.h>

extern u32 rng_state;

int integer(const char **at, int *out);
int decimal(const char **at, float base, float *out);
int divide(int value, int divisor);
int __aeabi_idiv(int num, int den);
long long __aeabi_idivmod(int num, int den);
unsigned int __aeabi_uidiv(unsigned num, unsigned den);
unsigned long long __aeabi_uidivmod(unsigned num, unsigned den);
u32 rng_next();

static inline int fast_floor(float val) {
    int i = static_cast<int>(val);
    return val < static_cast<float>(i) ? i - 1 : i;
}

static inline float fast_sqrt(float val) {
    float res;
    __asm__("vsqrt.f32 %0, %1" : "=t"(res) : "t"(val));
    return res;
}

#endif
