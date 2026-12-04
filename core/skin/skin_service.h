#ifndef NUMC3DS_SKIN_SERVICE_H
#define NUMC3DS_SKIN_SERVICE_H

#include "skin_types.h"

int skin_service_init();
int skin_service_scan_skins();
int skin_service_get_count();
CustomSkinEntry *skin_service_get_entry(int index);
CustomSkinEntry *skin_service_get_hovered_entry();
int skin_service_get_hovered_index();
void skin_service_set_hovered_index(int index);
int skin_service_toggle_model(int index);
const char *skin_service_get_model_name(int model_type);

u32 skin_hash_geometry_name(const char *name);
int skin_service_load_all_dynamic_packs(void *repo);
void *skin_service_get_first_dynamic_skin();
void *skin_service_find_dynamic_skin(const void *name_obj);

#endif
