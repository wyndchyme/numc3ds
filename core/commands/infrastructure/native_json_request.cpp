#include "../../ui/screens/chat/chat_ui.h"
#include "../../seams.h"
#include "native_json_request.h"
#include "../native_registry.h"
#include "../native_output.h"
#include "../../../diagnostics/commands/execution_trace.h"
#include "../../../diagnostics/network_debug.h"

using JsonRequestFn = u32 (*)(void *, void **, void *, int, void *);
constinit static NuMC3DS_Hook request_hook{};

static u32 request(void *commands, void **origin, void *json, int flags, void *error) {
    void *game = s->command_game ? s->command_game : chat_ui_session_game();
    if (!game) {
        game = s->host.minecraft_game;
    }
    if (!native_registry_attach(commands, game)) {
        return native_command_result_error();
    }
    bool traced = false;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, traced = diagnostic_command_json_begin(json, origin ? *origin : nullptr));
    const u32 result = reinterpret_cast<JsonRequestFn>(request_hook.trampoline)(commands, origin, json, flags, error);
    if (traced) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_command_json_end(result, static_cast<const NativeGstdString *>(error)));
    }
    return result;
}

int native_json_request_install() {
    request_hook.target = SEAM_MinecraftGame_requestCommandExecution;
    request_hook.replacement = reinterpret_cast<u32>(request);
    request_hook.expected[0] = 0xE92D4FFFu;
    request_hook.expected[1] = 0xE24DD0B4u;
    return s->host.install_hook(&request_hook);
}
