#ifndef NUMC3DS_WORLD_PACK_ACTIVATION_H
#define NUMC3DS_WORLD_PACK_ACTIVATION_H

#include "world_pack_selection.h"

int world_pack_activation_begin(void *game, const WorldPackSelection *selection);
int world_pack_activation_prepare(void *game, const WorldPackSelection *selection);
int world_pack_activation_end();
int world_pack_activation_install();

#endif
