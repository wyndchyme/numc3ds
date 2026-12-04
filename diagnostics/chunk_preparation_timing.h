#ifndef NUMC3DS_CHUNK_PREPARATION_TIMING_H
#define NUMC3DS_CHUNK_PREPARATION_TIMING_H
#include "timing.h"
void chunk_preparation_progress_sample(unsigned *attempts, unsigned *milliseconds, unsigned *maximum);
void chunk_preparation_progress_traversal_sample(unsigned *milliseconds, unsigned *maximum, unsigned *gap);
void chunk_preparation_timing_retry(unsigned started);
unsigned chunk_preparation_timing_traversal_begin();
void chunk_preparation_timing_traversal_end(unsigned started);
#endif
