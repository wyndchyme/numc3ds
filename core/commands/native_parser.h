#ifndef NUMC3DS_NATIVE_COMMAND_PARSER_H
#define NUMC3DS_NATIVE_COMMAND_PARSER_H

#include "native_types.h"

u32 command_parser_validate(void *parser, void *origin, const NativeGstdString *message);
void command_parser_name(NativeGstdString *out, void *parser, void *origin, const NativeGstdString *message);
void command_parser_json(void *parser, void *origin, const NativeGstdString *message, void *json);

#endif
