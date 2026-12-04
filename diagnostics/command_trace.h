#ifndef NUMC3DS_COMMAND_TRACE_H
#define NUMC3DS_COMMAND_TRACE_H
void native_command_trace(char marker);
void native_command_trace_begin();
const char *native_command_trace_end();
#include "text_log.h"
#endif
