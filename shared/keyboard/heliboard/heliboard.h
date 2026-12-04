#ifndef NUMC3DS_HELIBOARD_H
#define NUMC3DS_HELIBOARD_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { HELIBOARD_WORD_LIMIT = 48, HELIBOARD_RESULTS = 18, HELIBOARD_CONTEXT = 3, HELIBOARD_KEYS = 64 };
struct HeliBoardKey {
    int code, x, y, width, height;
};
struct HeliBoardResults {
    int words[HELIBOARD_RESULTS][HELIBOARD_WORD_LIMIT];
    int scores[HELIBOARD_RESULTS];
    int types[HELIBOARD_RESULTS];
    unsigned count;
};
/* consumes bytes on success and failure, keys are copied before return */
void *heliboard_open(void *bytes, unsigned size, const HeliBoardKey *keys, unsigned key_count);
void heliboard_close(void *dictionary);
int heliboard_history_open(void *dictionary, const char *directory);
int heliboard_flush(void *dictionary);
int heliboard_learn(void *dictionary, const int *word, unsigned length,
                    const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT], const int lengths[HELIBOARD_CONTEXT]);
int heliboard_query(void *dictionary, const int *word, unsigned length,
                    const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT], const int lengths[HELIBOARD_CONTEXT],
                    HeliBoardResults *results);
#ifdef __cplusplus
}
#endif
#endif
