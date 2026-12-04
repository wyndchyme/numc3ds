#ifndef NUMC3DS_STRONGHOLD_PLACEMENT_H
#define NUMC3DS_STRONGHOLD_PLACEMENT_H
#include "generation_world.h"

inline bool stronghold_placement_is_infinite(const void *feature) {
    /* overworld construction embeds the stronghold feature at +0x118 */
    const auto *source = static_cast<const u8 *>(feature) - 0x118;
    return generation_world_is_infinite(*reinterpret_cast<void *const *>(source + 8));
}
#endif
