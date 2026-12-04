#ifndef NUMC3DS_MAP_ITEM_H
#define NUMC3DS_MAP_ITEM_H

#include "../rt.h"

#include "../../diagnostics/map_trace.h"
void *map_savedata_for(void *level, void *item);
int is_locator_map(void *item);
void map_fill_blank_texture(void *tex);
void map_item_add_creative_items();
void on_recipes_register_recipes(void *recipes);
void *map_player_server_level(void *player);
void *on_empty_map_use(void *item_ptr, void *held, void *player);
int map_item_install_hooks();

#endif
