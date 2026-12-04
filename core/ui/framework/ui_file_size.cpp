#include "ui_file_size.h"

void ui_file_size(char *out, u32 capacity, u64 bytes) {
    /* Nintendo 3DS storage blocks are 128 KiB, rounded up */
    u64 blocks = (bytes >> 17) + ((bytes & 0x1FFFF) != 0);
    char digits[24];
    u32 n = 0;
    u32 used = 0;
    do {
        u64 quotient = 0;
        u32 remainder = 0;
        for (int bit = 63; bit >= 0; bit--) {
            remainder = (remainder << 1) | ((blocks >> bit) & 1);
            if (remainder >= 10) {
                remainder -= 10;
                quotient |= 1ULL << bit;
            }
        }
        digits[n++] = '0' + remainder;
        blocks = quotient;
    } while (blocks);
    if (!capacity) {
        return;
    }
    while (n && used + 1 < capacity) {
        out[used++] = digits[--n];
    }
    out[used] = 0;
}
