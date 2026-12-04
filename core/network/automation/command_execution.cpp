#include "command_execution.h"
#include "../../hook_manager.h"
#include "../../commands/native_output.h"

namespace automation {
namespace {

constinit NuMC3DS_Hook response_hook{};
constinit NuMC3DS_Hook status_response_hook{};
constinit CommandResponseSink response_sink{};

void send_command_response(const NativeGstdString &request_id, const NativeGstdString &response) {
    const char *bytes;
    u32 length;
    if (response_sink && native_string_view(&response, &bytes, &length)) {
        response_sink(request_id, {bytes, length});
    }
}

void command_response(NativeGstdString *out, const NativeGstdString *request_id, const NativeJsonValue *body) {
    reinterpret_cast<decltype(&command_response)>(response_hook.trampoline)(out, request_id, body);
    send_command_response(*request_id, *out);
}

void command_status_response(NativeGstdString *out, const NativeGstdString *request_id) {
    reinterpret_cast<decltype(&command_status_response)>(status_response_hook.trampoline)(out, request_id);
    send_command_response(*request_id, *out);
}

}

int install_command_response_sink(CommandResponseSink sink) {
    int result = hook_install_layer_pair(&response_hook, SEAM_Automation_Response_commandResponse,
                                         command_response, 0xE92D4070u, 0xE24DD040u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&status_response_hook, SEAM_Automation_Response_commandResponseStatus,
                                     command_status_response, 0xE92D4070u, 0xE24DD060u);
    if (result) {
        hook_manager_remove(&response_hook);
        return result;
    }
    response_sink = sink;
    return 0;
}

u32 request_command_execution(void *commands, NativeOwnedCommandOrigin origin, NativeJsonValue &body,
                              bool require_encryption, NativeGstdString &error) {
    if (!commands || !origin) {
        return native_command_result_error();
    }
    void *native_origin = origin.release();
    using Request = u32 (*)(void *, void **, NativeJsonValue *, int, NativeGstdString *);
    const u32 result = reinterpret_cast<Request>(SEAM_MinecraftGame_requestCommandExecution)(
        commands, &native_origin, &body, require_encryption, &error);
    origin.reset(native_origin);
    return result;
}

}
