#ifndef NUMC3DS_WORLD_PACK_SERVICE_H
#define NUMC3DS_WORLD_PACK_SERVICE_H

#include "world_pack_selection.h"

int world_pack_service_install();
void world_pack_service_bind_game(void *game);
int world_pack_service_edit(void *game, const char *world, int legacy_index);
WorldPackSelection *world_pack_service_selection();
int world_pack_service_commit(void *screen);
int world_pack_service_prepare_export(const char *world);
void world_pack_service_arm_creation();
void world_pack_service_leave(void *game);
int world_pack_service_required();
int world_pack_service_has_stack();
int world_pack_service_preload(void *game);

#endif
