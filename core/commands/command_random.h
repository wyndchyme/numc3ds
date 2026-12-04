#ifndef NUMC3DS_COMMAND_RANDOM_H
#define NUMC3DS_COMMAND_RANDOM_H

struct CommandRandom {
    unsigned words[0x275];
};
static_assert(sizeof(CommandRandom) == 0x9D4);

int command_random_construct(CommandRandom *random);
unsigned command_random_local_next_u32(CommandRandom *random);
unsigned command_random_next_u32(void *level);

#endif
