#ifndef NUMC3DS_WORLD_PACK_BUNDLE_H
#define NUMC3DS_WORLD_PACK_BUNDLE_H

#include "../rt.h"
struct WorldPackBundle;
WorldPackBundle *world_pack_bundle_begin(const char *world, const char *destination);
int world_pack_bundle_measure_step(WorldPackBundle *bundle);
int world_pack_bundle_copy_step(WorldPackBundle *bundle);
u64 world_pack_bundle_bytes(WorldPackBundle *bundle);
void world_pack_bundle_close(WorldPackBundle *bundle);

#endif
