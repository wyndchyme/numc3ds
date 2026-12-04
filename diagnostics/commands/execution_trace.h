#pragma once

#include "../../core/commands/native_types.h"

namespace server_commands {
struct Definitions;
}

void diagnostic_command_execution(void *commands, const NativeGstdString *message, const NativeGstdString *error,
                                  u32 result, void *origin);
bool diagnostic_command_json_begin(void *json, void *origin);
void diagnostic_command_json_end(u32 result, const NativeGstdString *error);
void diagnostic_command_definitions(const server_commands::Definitions &definitions, bool valid);
