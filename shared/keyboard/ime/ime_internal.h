#ifndef NUMC3DS_IME_INTERNAL_H
#define NUMC3DS_IME_INTERNAL_H
// clang-format off
#include "ime.h"
#include "../heliboard/heliboard.h"
extern "C" {
#include "../../../vendor/openwnn/libwnnDictionary/include/nj_lib.h"
#include "../../../vendor/openwnn/libwnnDictionary/include/nj_ext.h"
#include "../../../vendor/openwnn/libwnnDictionary/include/nj_dic.h"
}
// clang-format on
enum {
    IME_POS_BYTES = 128,
    IME_JAPANESE_HISTORY_CAPACITY = 2000,
};
struct ImeWord {
    NJ_CHAR text[51], reading[51];
    int score;
    unsigned recent;
    unsigned short left, right;
};
struct ImeSegment {
    unsigned start, length;
    ImeWord word;
};
struct ImeLearned {
    ImeWord word;
    NJ_CHAR previous_reading[51], previous_text[51];
    unsigned hits, stamp;
};
struct ImeSession {
    unsigned magic;
    int error, mode;
    unsigned language;
    void *alphabetic;
    ImeAlphabeticQuery alphabetic_query;
    ImeAlphabeticLearn alphabetic_learn;
    int alphabetic_words[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT];
    int alphabetic_lengths[HELIBOARD_CONTEXT];
    NJ_CLASS engine;
    NJ_CHAR reading[51], original[51];
    unsigned length, count;
    unsigned selected, bar_first, bar_next, bar_count;
    unsigned bar_touch_origin, bar_pressed;
    int bar_bounds[4];
    int widths[100], slots[12][5];
    char candidates[100][IME_UTF8_CAPACITY];
    ImeWord candidate_words[100];
    unsigned char suffix_connect[51][IME_POS_BYTES];
    ImeWord sentence_word[51];
    int sentence_score[51];
    unsigned char predecessor[51], valid[51];
    ImeSegment segments[51];
    unsigned segment_count, active_segment;
    ImeLearned history[IME_JAPANESE_HISTORY_CAPACITY];
    unsigned history_count, clock, dirty;
    ImeWord previous;
    char output[IME_UTF8_CAPACITY], segment_utf8[IME_UTF8_CAPACITY];
};
using ImeVisitor = int (*)(ImeSession *, const ImeWord *, void *);
void ime_zero(void *, unsigned);
int ime_decode(const char *, unsigned, NJ_CHAR *);
int ime_encode(const NJ_CHAR *, char *, unsigned);
unsigned ime_units(const NJ_CHAR *);
void ime_copy(NJ_CHAR *, const NJ_CHAR *, unsigned);
int ime_equal(const NJ_CHAR *, const NJ_CHAR *);
int ime_boundary(const NJ_CHAR *, unsigned);
void ime_normalize(NJ_CHAR *);
int ime_scan(ImeSession *, const NJ_CHAR *, int, int, int, const ImeWord *, ImeVisitor, void *);
int ime_katakana(ImeSession *, const NJ_CHAR *reading);
int ime_half_katakana(ImeSession *, const NJ_CHAR *reading);
int ime_connect(int, int);
int ime_clause_candidates(ImeSession *, const NJ_CHAR *, int, int);
int ime_best_clause(ImeSession *, const NJ_CHAR *, int, ImeWord *);
int ime_convert_range(ImeSession *, unsigned, unsigned, unsigned);
int ime_prepare_segment(ImeSession *);
int ime_offer(ImeSession *, const ImeWord *, int);
int ime_literal(ImeSession *, const NJ_CHAR *, int);
void ime_clear_candidates(ImeSession *);
unsigned ime_learning_recency(const ImeSession *, const ImeWord *);
int ime_learning_score(const ImeSession *, const ImeWord *);
int ime_learn(ImeSession *, const ImeWord *);
void ime_history_suggestions(ImeSession *, const NJ_CHAR *, int);
int ime_english_query(ImeSession *);
unsigned ime_english_case(const ImeSession *);
void ime_english_shape(ImeWord *, unsigned);
unsigned ime_character_value(NJ_CHAR);
NJ_CHAR ime_character_unit(unsigned);
unsigned ime_character_lower(unsigned);
unsigned ime_character_upper(unsigned);
#endif
