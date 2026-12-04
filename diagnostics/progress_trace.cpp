#include "progress_trace.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "sd_logger.h"

static void text(char *out, unsigned *n, const char *value) {
    unsigned i = 0;
    if (!value) {
        return;
    }
    while (value[i] && i < 512u && *n < 740u) {
        unsigned char c = static_cast<unsigned char>(value[i++]);
        out[(*n)++] = c < 32u ? '_' : static_cast<char>(c);
    }
}

static void number(char *out, unsigned *n, unsigned long long value) {
    char digits[20];
    unsigned count = 0;
    do {
        unsigned remainder = 0;
        unsigned long long quotient = 0;
        /* Freestanding ARM build has no 64-bit division runtime */
        for (int bit = 63; bit >= 0; bit--) {
            remainder = remainder * 2u + static_cast<unsigned>((value >> bit) & 1u);
            if (remainder >= 10u) {
                remainder -= 10u;
                quotient |= 1ull << bit;
            }
        }
        digits[count++] = '0' + remainder;
        value = quotient;
    } while (value);
    while (count && *n < 740u) {
        out[(*n)++] = digits[--count];
    }
}

void progress_trace(const char *area, const char *step, const char *path, unsigned long long offset,
                    unsigned long long bytes, s32 result) {
    char line[768];
    unsigned n = 0;
    if (!sd_logger_enabled() || !s || s == reinterpret_cast<State *>(0xFFFFFFFFu) || !s->host.debug_string ||
        sd_logger_busy()) {
        return;
    }
    text(line, &n, "NuMC3DS trace ms=");
    number(line, &n, reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)());
    text(line, &n, " ");
    text(line, &n, area);
    text(line, &n, " step=");
    text(line, &n, step);
    text(line, &n, " offset=");
    number(line, &n, offset);
    text(line, &n, " bytes=");
    number(line, &n, bytes);
    text(line, &n, " result=0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        line[n++] = "0123456789ABCDEF"[(static_cast<u32>(result) >> shift) & 15];
    }
    text(line, &n, " path=\"");
    text(line, &n, path);
    line[n++] = '"';
    line[n++] = '\n';
    s->host.debug_string(line, n);
    if (result < 0) {
        sd_logger_request_flush();
    }
}

void progress_trace_flush() {
    sd_logger_flush();
}
