#ifndef NUMC3DS_SPREAD_PLAYERS_SERVICE_H
#define NUMC3DS_SPREAD_PLAYERS_SERVICE_H
#include <span>

struct SpreadPlayersResult {
    float minimum_distance;
};

int command_spread_players(void *source, std::span<void *const> targets, float center_x,
                           float center_z, float spread_distance, float max_range, SpreadPlayersResult *result);

#endif
