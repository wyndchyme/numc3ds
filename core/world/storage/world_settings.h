#ifndef NUMC3DS_WORLD_SETTINGS_H
#define NUMC3DS_WORLD_SETTINGS_H

#include "../world_rules.h"

int world_settings_save_cheats(void *game, const char *world_id, int enabled, int *achievements_disabled);
void world_settings_apply_creation_cheats(void *settings, int enabled);
void world_settings_apply_pack_theme(void *data, unsigned theme);

#endif
