#ifndef NUMC3DS_STRUCTURE_TEST_FAST_H
#define NUMC3DS_STRUCTURE_TEST_FAST_H

int structure_test_fast_install();
/* returns 1 when LargeFeature::apply can skip the candidate chunk because its structure test is known to fail
   context is the worldgen context apply captured */
int structure_test_fast_skip_candidate(void *feature, void *random, int chunk_x, int chunk_z,
                                       void *context) asm("structure_test_fast_skip_candidate");
/* Forgets every recorded result, call when a dimension, and with it its generator, is torn down */
void structure_test_fast_reset();

#endif
