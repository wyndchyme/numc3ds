#include "../command_random.h"
#include "../../internal.h"

namespace {

struct LevelRandomView {
    u8 reserved00[0x290];
    CommandRandom random;
};
static_assert(offsetof(LevelRandomView, random) == 0x290);

}  // namespace

int command_random_construct(CommandRandom *random) {
    if (!random) {
        return 0;
    }
    const u32 seed = reinterpret_cast<u32 (*)()>(SEAM_PlatformRandom_generateSeed32)();
    reinterpret_cast<void (*)(void *, u32)>(SEAM_Random_constructLazy)(random, seed);
    return 1;
}

unsigned command_random_local_next_u32(CommandRandom *random) {
    return reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt)(random);
}

unsigned command_random_next_u32(void *level) {
    return command_random_local_next_u32(&static_cast<LevelRandomView *>(level)->random);
}
