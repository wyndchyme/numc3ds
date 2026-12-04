#ifndef NUMC3DS_GENERATION_WORLD_H
#define NUMC3DS_GENERATION_WORLD_H
#include "../../game_views.h"
#include "../world_rules.h"

inline bool generation_world_is_infinite(const void *level) {
    const auto &data = static_cast<const LevelView *>(level)->data;
    return world_is_infinite(data.world_size, data.generator);
}
#endif
