#ifndef NUMC3DS_DIAGNOSTIC_SKIN_TRACE_H
#define NUMC3DS_DIAGNOSTIC_SKIN_TRACE_H

#include "network_debug.h"

void diagnostic_skin_wire_texture_rejected(const char *path, u32 length);
void diagnostic_skin_wire_native_begin(u32 skin, const char *id);
void diagnostic_skin_wire_native_source(const char *path, u32 platform);
void diagnostic_skin_wire_mapped(const char *path);
void diagnostic_skin_wire_native_result(const char *path, s32 result);

#endif
