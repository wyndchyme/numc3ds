#ifndef NUMC3DS_GLOBAL_RESOURCES_H
#define NUMC3DS_GLOBAL_RESOURCES_H
#include "world_pack_selection.h"
int global_resources_startup(void *game);
int global_resources_edit(void *game, WorldPackSelection *selection);
int global_resources_commit(void *game, const WorldPackSelection *selection);
int global_resources_restore(void *game);
#endif
