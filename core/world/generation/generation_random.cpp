#include "generation_random.h"

void generation_random_seed(void *random, u32 value) {
    auto *state = static_cast<u32 *>(random);
    state[0] = state[1] = value;
    state[625] = 625;
    static_cast<u8 *>(random)[2504] = 0;
    state[627] = 0;
    for (unsigned i = 1; i < 398; i++) {
        value = (value ^ (value >> 30)) * 0x6C078965u + i;
        state[i + 1] = value;
    }
    state[625] = 624;
    state[628] = 398;
}
