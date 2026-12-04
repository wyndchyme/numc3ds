#ifndef NUMC3DS_BEHAVIOR_PACK_SERVICE_H
#define NUMC3DS_BEHAVIOR_PACK_SERVICE_H

#include "world_pack_selection.h"

void behavior_pack_service_discover(void *repository);
int behavior_pack_service_edit(const char *world);
WorldPackSelection *behavior_pack_service_selection();
int behavior_pack_service_commit();
int behavior_pack_service_editing_world();
void behavior_pack_service_arm_creation();
int behavior_pack_service_created(const char *world);
int behavior_pack_selection_load(const char *world, WorldPackSelection *selection);
int behavior_pack_service_apply(void *game, const char *world, const WorldPackSelection *resources);
void behavior_pack_service_leave(void *game);
void *behavior_pack_service_stack();
void *behavior_pack_service_resources();

#endif
