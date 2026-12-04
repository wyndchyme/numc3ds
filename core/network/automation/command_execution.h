#ifndef NUMC3DS_AUTOMATION_COMMAND_EXECUTION_H
#define NUMC3DS_AUTOMATION_COMMAND_EXECUTION_H

#include "../../commands/command_origin_clone.h"
#include "../../commands/native_types.h"
#include <string_view>

namespace automation {

using CommandResponseSink = void (*)(const NativeGstdString &request_id, std::string_view json);

// Invoke on the game thread, the sink borrows the request ID and serialized response during the call
int install_command_response_sink(CommandResponseSink sink);

// consumes the origin, the error string must already be initialized
u32 request_command_execution(void *commands, NativeOwnedCommandOrigin origin, NativeJsonValue &body,
                              bool require_encryption, NativeGstdString &error);

}

#endif
