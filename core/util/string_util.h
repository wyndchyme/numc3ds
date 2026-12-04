#ifndef NUMC3DS_STRING_UTIL_H
#define NUMC3DS_STRING_UTIL_H

#include <3ds/types.h>

void cp(void *d, const void *v, u32 n);
void zero(void *d, u32 n);
void copy_text(char *d, const char *text, unsigned max);
unsigned text_len(const char *t);
int copy_text_checked(char *out, unsigned capacity, const char *text);
int append_text_checked(char *out, unsigned capacity, const char *text);
int append_u32_checked(char *out, unsigned capacity, u32 value);
int streq(const char *a, const char *b);
/* Orders terminated text by unsigned byte value, like strcmp */
int text_compare(const char *a, const char *b);
int str_case_eq(const char *a, const char *b);
/* compare text up to its terminator; text with no terminator within capacity never matches */
int text_equal_within(const char *left, const char *right, unsigned capacity);
int text_starts_with(const char *text, const char *prefix);
/* index of the first value, or the text length when value is absent */
unsigned text_index_of(const char *text, char value);
/* not constant time; use secure_equal for secrets */
int bytes_equal(const void *left, const void *right, u32 length);
const char *spaces(const char *p);
const char *word(const char *p, char *out, unsigned cap);
/* capacity includes the terminator, return zero for insufficient space */
int append(char *out, unsigned capacity, unsigned *len, const char *text);
int append_int(char *out, unsigned capacity, unsigned *len, int value);
u32 make_str(u32 *out, const char *t);
void drop_str(u32 *h);
void release_obj(void *o);
const char *strip_ns(const char *n);

#endif
