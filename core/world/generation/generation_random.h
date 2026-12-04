#ifndef NUMC3DS_GENERATION_RANDOM_H
#define NUMC3DS_GENERATION_RANDOM_H
#include <3ds/types.h>

struct GenerationRandom {
    u32 words[0x275];
};

void generation_random_seed(void *random, u32 value);
#endif
