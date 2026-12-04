#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_MODULE_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_MODULE_TRACE_H

#include "../network_debug.h"

void diagnostic_network_module_event(const char *event, s32 result);
void diagnostic_network_module_begin(u32 level);
void diagnostic_network_module_complete();

#endif
