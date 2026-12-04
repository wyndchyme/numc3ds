#ifndef NUMC3DS_NATIVE_COMMAND_RESULT_FORMATTER_H
#define NUMC3DS_NATIVE_COMMAND_RESULT_FORMATTER_H

#include "native_schema.h"

struct NativeCommandFormatString {
    NativeGstdString format;
    NativeGstdString color;
    NativeVector parameter_names;
    NativeVector conditions;
};

bool native_command_overload_create_formats(NativeCommandOverload *overload, unsigned count,
                                            NativeCommandFormatString **out);

int native_command_overload_set_format_strings(NativeCommandOverload *overload, const NativeSchemaOverload *schema);

#endif
