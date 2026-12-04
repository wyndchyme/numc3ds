#include "wsserver.h"
#include "native_output.h"
#include "native_property_bag.h"
#include "../network/automation/automation_client.h"
#include "../state.h"

u32 wsserver_validate(void *, void *, void *input, void *output) {
    const char *uri = native_bag_get_string(input, "serverUri");
    if (!uri || !*uri) {
        return native_command_output_error(output, "commands.wsserver.invalid.url");
    }
    return native_command_result_at(SEAM_CommandResult_stepDone);
}

u32 wsserver_connect(void *, void *, void *input, void *output) {
    void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(s->host.minecraft_game);
    const char *requested_uri = native_bag_get_string(output, "requestedUri");
    if (requested_uri && *requested_uri) {
        switch (automation::connection_state(client)) {
            case automation::TransportState::Connected:
                return native_command_result_at(SEAM_CommandResult_stepDone);
            case automation::TransportState::Connecting:
                return native_command_result_at(SEAM_CommandResult_executionIncomplete);
            case automation::TransportState::Disconnected:
                return native_command_output_error(output, "commands.wsserver.request.failed", requested_uri);
        }
    }
    const char *uri = native_bag_get_string(input, "serverUri");
    if (!uri || !*uri) {
        return native_command_output_error(output, "commands.wsserver.invalid.url");
    }
    switch (automation::connect(client, uri)) {
        case automation::ConnectResult::Started:
        case automation::ConnectResult::AlreadyConnected:
            native_bag_set_string(output, "requestedUri", uri);
            return native_command_result_at(SEAM_CommandResult_executionIncomplete);
        case automation::ConnectResult::AlreadyConnecting:
            return native_command_output_error(output, "commands.wsserver.request.existing");
        case automation::ConnectResult::InvalidUri:
            return native_command_output_error(output, "commands.wsserver.invalid.url");
        case automation::ConnectResult::Unavailable:
            return native_command_output_error(output, "commands.wsserver.request.failed", uri);
    }
    __builtin_unreachable();
}

u32 wsserver_complete(void *, void *, void *, void *) {
    return native_command_result_success();
}
