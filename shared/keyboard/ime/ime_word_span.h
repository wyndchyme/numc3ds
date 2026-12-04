#ifndef NUMC3DS_IME_WORD_SPAN_H
#define NUMC3DS_IME_WORD_SPAN_H
#include "ime_internal.h"
struct ImeWordSpan {
    unsigned caret, index, run_start, run_units, run_end, valid, blocked, previous;
    unsigned start, end, found;
    NJ_CHAR run[51];
    char key[IME_UTF8_CAPACITY];
};
int ime_word_letter(unsigned codepoint);
void ime_word_begin(ImeWordSpan *span, unsigned caret);
void ime_word_feed(ImeWordSpan *span, unsigned codepoint);
void ime_word_finish(ImeWordSpan *span);
#endif
