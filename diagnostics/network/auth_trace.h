#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_AUTH_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_AUTH_TRACE_H

#include "../network_debug.h"

void diagnostic_login_builder_skin_upload(const char *id, u32 bytes, u32 slim, u32 custom_3d);
void diagnostic_login_builder_built_payload(u32 length);
void diagnostic_login_builder_failed();
void diagnostic_login_reader_event(const char *event, u32 protocol);

#endif
