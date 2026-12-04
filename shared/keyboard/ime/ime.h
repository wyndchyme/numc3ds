#ifndef NUMC3DS_IME_H
#define NUMC3DS_IME_H
#include "../heliboard/heliboard.h"

using ImeAlphabeticQuery = int (*)(void *, const int *, unsigned, const int[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                                   const int[HELIBOARD_CONTEXT], HeliBoardResults *);
using ImeAlphabeticLearn = int (*)(void *, const int *, unsigned, const int[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                                   const int[HELIBOARD_CONTEXT]);
enum {
    IME_LIMIT = 50,
    IME_CANDIDATES = 100,
    IME_UTF8_CAPACITY = 205,
};
enum {
    IME_JAPANESE,
    IME_ENGLISH,
    IME_FRENCH,
    IME_GERMAN,
    IME_ITALIAN,
    IME_SPANISH,
    IME_DUTCH,
    IME_PORTUGUESE,
    IME_RUSSIAN,
    IME_LANGUAGE_COUNT
};
enum {
    IME_INVALID_ARGUMENT = -1,
    IME_INVALID_ENCODING = -2,
    IME_TEXT_LIMIT = -3,
    IME_RESULT_ERROR = -4,
    IME_WORKSPACE_FULL = -5
};
/* session storage belongs to the caller, dictionary contexts are borrowed */
unsigned ime_session_size();
int ime_initialize(void *memory, unsigned bytes);
/* the aligned Japanese table buffer stays borrowed until detached with a null buffer */
int ime_japanese_dictionary(void *memory, const void *data, unsigned bytes);
/* the alphabetic decoder stays borrowed until detached with a null pointer */
void ime_set_alphabetic(void *memory, void *dictionary);
/* a query adapter returns one while pending, its context stays borrowed until detached */
void ime_set_alphabetic_query(void *memory, ImeAlphabeticQuery query);
void ime_set_alphabetic_learn(void *memory, ImeAlphabeticLearn learn);
int ime_learn_text(void *memory, const char *utf8, unsigned bytes);
void ime_alphabetic_context(void *memory, const int words[3][48], const int lengths[3]);
int ime_set_language(void *memory, unsigned language);
/* mode: 0 prediction (empty input requests contextual words). 1 segmented conversion */
int ime_query(void *memory, const char *utf8, unsigned bytes, int mode);
int ime_count(const void *memory);
const char *ime_candidate(const void *memory, unsigned index);
/* selection previews a candidate, commit learns the accepted text */
int ime_choose(void *memory, unsigned index);
int ime_commit(void *memory, unsigned index);
const char *ime_output(const void *memory);
int ime_cancel(void *memory);
void ime_context_reset(void *memory);
unsigned ime_segment_count(const void *memory);
int ime_segment_active(const void *memory);
int ime_segment_start(const void *memory, unsigned index);
int ime_segment_length(const void *memory, unsigned index);
const char *ime_segment_text(void *memory, unsigned index);
const char *ime_conversion_text(void *memory);
int ime_segment_focus(void *memory, unsigned index);
int ime_segment_resize(void *memory, int direction);
/* OpenWnn learning persists as a checked byte stream, Alphabetic history belongs to HeliBoard */
unsigned ime_japanese_history_count(const void *memory);
unsigned ime_japanese_history_bytes(const void *memory);
int ime_japanese_history_dirty(const void *memory);
int ime_japanese_history_export(const void *memory, void *destination, unsigned capacity);
int ime_japanese_history_import(void *memory, const void *source, unsigned bytes);
void ime_japanese_history_saved(void *memory);
unsigned ime_japanese_history_revision(const void *memory);
void ime_bar_width(void *memory, unsigned index, int width);
void ime_bar_layout(void *memory);
int ime_bar_value(const void *memory, unsigned slot, unsigned field);
int ime_bar_bounds(void *memory, int x, int y, int width, int height);
int ime_bar_control(const void *memory, unsigned control, unsigned field);
int ime_bar_count(const void *memory);
int ime_bar_selected(const void *memory);
/* Events use KEYBOARD_TOUCH_*, only a release on the original candidate accepts it */
int ime_bar_touch(void *memory, unsigned event, int x, int y);
int ime_bar_highlight(const void *memory, int focused);
void ime_bar_move(void *memory, int direction);
int ime_bar_can_scroll(const void *memory);
void ime_bar_scroll(void *memory, int direction);
void ime_bar_page(void *memory, int direction);
int ime_bar_select(void *memory, unsigned index);
int ime_status(const void *memory);
#endif
