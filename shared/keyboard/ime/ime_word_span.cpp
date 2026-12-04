#include "ime_word_span.h"
int ime_word_letter(unsigned cp) {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           (cp >= 0xc0 && cp <= 0x2af && cp != 0xd7 && cp != 0xf7) || (cp >= 0x400 && cp <= 0x52f);
}
static void flush(ImeWordSpan *span, unsigned separator) {
    if (span->run_units && span->valid && !span->blocked && separator != ':' && span->caret > span->run_start &&
        span->caret <= span->run_end) {
        unsigned count = span->caret - span->run_start;
        NJ_CHAR key[51];
        ime_copy(key, span->run, count);
        if (ime_encode(key, span->key, sizeof(span->key)) >= 0) {
            span->start = span->run_start;
            span->end = span->run_end;
            span->found = 1;
        }
    }
    span->run_units = 0;
}
void ime_word_begin(ImeWordSpan *span, unsigned caret) {
    ime_zero(span, sizeof(*span));
    span->caret = caret;
}
void ime_word_feed(ImeWordSpan *span, unsigned cp) {
    int apostrophe = cp == '\'' || cp == 0x2019;
    int hyphen = cp == '-';
    int digit = cp >= '0' && cp <= '9';
    if (ime_word_letter(cp) || digit || ((apostrophe || hyphen) && span->run_units)) {
        if (!span->run_units) {
            span->run_start = span->index;
            span->valid = !digit;
            span->blocked = span->previous == '/' || span->previous == '@' || span->previous == '#' ||
                            span->previous == '\\' || span->previous == ':';
        }
        if (digit) {
            span->valid = 0;
        }
        if (span->run_units < 50) {
            unsigned char *p = reinterpret_cast<unsigned char *>(&span->run[span->run_units]);
            if (apostrophe) {
                cp = '\'';
            }
            p[0] = static_cast<unsigned char>(cp >> 8);
            p[1] = static_cast<unsigned char>(cp);
        } else {
            span->valid = 0;
        }
        span->run_units++;
        span->run_end = span->index + 1;
    } else {
        flush(span, cp);
    }
    span->previous = cp;
    span->index++;
}
void ime_word_finish(ImeWordSpan *span) {
    flush(span, 0);
}
