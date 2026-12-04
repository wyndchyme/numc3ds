#ifndef NUMC3DS_RESOURCE_PACK_SERVICE_H
#define NUMC3DS_RESOURCE_PACK_SERVICE_H

#include "resource_pack_types.h"

int resource_pack_service_init();
int resource_pack_service_discover_custom_packs();
int resource_pack_service_get_count();
CustomResourcePackEntry *resource_pack_service_get_entry(int index);
CustomResourcePackEntry *resource_pack_service_get_by_uuid(const char *uuid);
int resource_pack_service_register_custom_packs(void *repo);
int resource_pack_service_load_file(const char *pack_path, const char *rel_path, char **out_buf, u32 *out_len);
int resource_pack_service_has_resource(void *pack, const char *rel_path);

#endif
