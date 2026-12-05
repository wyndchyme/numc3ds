#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_CAPE_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_CAPE_TRACE_H

#include "../network_debug.h"

void diagnostic_player_list_skin(const u8 *uuid, u32 bytes, int has_cape, int accepted);
void diagnostic_remote_skin_cape(const char *registered_name, const char *event);
void diagnostic_skin_info_cape(const char *registered_name, u32 cape_geometry, int applied);

#endif
