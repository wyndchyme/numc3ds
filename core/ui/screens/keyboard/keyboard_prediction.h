#ifndef NUMC3DS_KEYBOARD_PREDICTION_H
#define NUMC3DS_KEYBOARD_PREDICTION_H

#include "../../../../shared/keyboard/heliboard/heliboard.h"

/* loading, replacement and close execute on the worker, calls return without waiting */
void *keyboard_prediction_prepare(unsigned language);
void keyboard_prediction_close(void *context);
/* zero while loading, one when ready, or a negative load failure */
int keyboard_prediction_ready(void *context);
/* borrowed until the next prepare or close request on the screen thread */
const void *keyboard_prediction_japanese(void *context);
/* returns one while the worker is searching, zero with results, or a negative error */
int keyboard_prediction_query(void *context, const int *word, unsigned length,
                              const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                              const int lengths[HELIBOARD_CONTEXT], HeliBoardResults *results);
/* consume completion notifications on the screen thread */
int keyboard_prediction_poll();
int keyboard_prediction_learn(void *context, const int *word, unsigned length,
                              const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                              const int lengths[HELIBOARD_CONTEXT]);

#endif
