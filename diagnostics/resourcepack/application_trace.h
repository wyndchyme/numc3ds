#ifndef NUMC3DS_PACK_APPLICATION_TRACE_H
#define NUMC3DS_PACK_APPLICATION_TRACE_H

#include "../network_debug.h"

struct WorldPackSelection;

void diagnostic_pack_application_stage(const char *scope, const char *stage, const char *path, int result);
void diagnostic_pack_definition_stack(void *manager);
void diagnostic_pack_application_selection(const char *scope, const char *path, const WorldPackSelection *selection,
                                           int result);

#endif
