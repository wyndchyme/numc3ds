#ifndef NUMC3DS_REMOTE_SKIN_SERVICE_H
#define NUMC3DS_REMOTE_SKIN_SERVICE_H

#include "skin_types.h"
#include "../commands/native_types.h"

int remote_skin_service_install_hook();
void *remote_skin_service_find(const char *name, u32 name_len);
const char *remote_skin_service_wire_id(const void *skin);
int remote_skin_service_register(const u8 *uuid_16, const char *skin_id, const u8 *rgba_bytes, u32 rgba_len,
                                 const char *geometry_name, const u8 *geometry_data, u32 geometry_data_len,
                                 const u8 *cape_rgba, u32 cape_rgba_len, char *out_registered_name,
                                 u32 out_capacity);
void remote_skin_service_reset();
/* the local player's cape, from its own PlayerList entry: a registered remote skin name, or null for none */
void remote_skin_service_set_local_cape(const char *registered_name);

#endif
