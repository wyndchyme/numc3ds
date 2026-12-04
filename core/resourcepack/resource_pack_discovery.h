#ifndef NUMC3DS_RESOURCE_PACK_DISCOVERY_H
#define NUMC3DS_RESOURCE_PACK_DISCOVERY_H

#include "resource_pack_types.h"

int resource_pack_discovery_scan(CustomResourcePackEntry *entries, int max_entries);
int resource_pack_parse_manifest(const char *json_text, char *name_out, unsigned name_cap, char *uuid_out,
                                 unsigned uuid_cap, char *version_out, unsigned version_cap, char *desc_out,
                                 unsigned desc_cap);
u32 resource_pack_build_resindex(const char *pack_dir, u32 **out_hashes);
u32 resource_pack_build_inventory(const char *pack_dir, u32 **out_hashes,
                                          unsigned long long *out_bytes);
u32 resource_pack_joaat_hash(const char *str);

void resource_pack_sort_hashes(u32 *hashes, u32 count);
#endif
