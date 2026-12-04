#ifndef NUMC3DS_STATE_H
#define NUMC3DS_STATE_H
#include "rt.h"

struct State {
    u32 magic, size;
    NuMC3DS_HostAbi host;

    void *minecraft_commands;
    void *command_parser;
    void *command_game;
};

extern State *s;

#endif
