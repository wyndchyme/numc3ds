#include "native_command_system.h"
#include "../native_registry.h"
#include "../native_output.h"
#include "../native_schema.h"
#include "../native_parser.h"
#include "../native_property_bag.h"
#include "block_command_origin.h"
#include "../command_origin_clone.h"
#include "native_json_request.h"
#include "../server/server_commands.h"
#include "../../network/automation/automation_client.h"
#include "../../../diagnostics/commands/execution_trace.h"
#include "../../../diagnostics/network_debug.h"

constinit static NuMC3DS_Hook state_command_request{};
constinit static NuMC3DS_Hook state_commands_ctor{};
constinit static NuMC3DS_Hook state_command_valid{};
constinit static NuMC3DS_Hook state_command_name{};
constinit static NuMC3DS_Hook state_command_json{};
constinit static NuMC3DS_Hook state_command_overload{};

using MinecraftCommandsCtorFn = void *(*)(void *, void *, void *);
using RequestCommandExecutionFn = u32 (*)(void *, void **, void *, void *);
using CommandOverloadGetCallbackFn = void (*)(NativeCommandCallback *, NativeCommandOverload *, u32);

static u32 command_parser_is_valid_slash_command(void *parser, void *origin, NativeGstdString *message) {
    return command_parser_validate(parser, origin, message);
}

static void command_parser_get_command_name(NativeGstdString *out, void *parser, void *origin,
                                            NativeGstdString *message) {
    command_parser_name(out, parser, origin, message);
}

static void command_parser_get_command_json(void *parser, void *origin, NativeGstdString *message, void *json) {
    native_registry_prepare_local_parser(parser, origin);
    command_parser_json(parser, origin, message, json);
}

static void *minecraft_commands_ctor(void *self, void *owner, void *parser_context) {
    server_commands_reset();
    void *result =
        reinterpret_cast<MinecraftCommandsCtorFn>(state_commands_ctor.trampoline)(self, owner, parser_context);
    s->minecraft_commands = result ? result : self;
    s->command_game = s->host.minecraft_game;
    return result;
}

static u32 request_command_execution(void *minecraft_commands, void **origin, void *message, void *error) {
    void *game = s->command_game ? s->command_game : s->host.minecraft_game;
    if (minecraft_commands) {
        native_registry_attach(minecraft_commands, game);
    }
    return native_command_execute_original(minecraft_commands, origin, message, error);
}

static void command_overload_get_callback(NativeCommandCallback *callback, NativeCommandOverload *overload, u32 index) {
    native_command_trace('O');
    reinterpret_cast<CommandOverloadGetCallbackFn>(state_command_overload.trampoline)(callback, overload, index);
    native_command_trace(callback && callback->invoker ? 'C' : 'c');
}

int native_command_system_install_hook() {
    NuMC3DS_Hook *constructor = &state_commands_ctor, *execution = &state_command_request,
                 *command_valid = &state_command_valid, *command_name = &state_command_name,
                 *command_json = &state_command_json, *command_overload = &state_command_overload;
    constructor->target = SEAM_MinecraftCommands_ctor;
    constructor->replacement = reinterpret_cast<u32>(minecraft_commands_ctor);
    constructor->expected[0] = 0xE92D43F8u;
    constructor->expected[1] = 0xE1A04000u;
    if (s->host.install_hook(constructor)) {
        return -40;
    }
    execution->target = SEAM_RequestCommandExecution;
    execution->replacement = reinterpret_cast<u32>(request_command_execution);
    execution->expected[0] = 0xE92D4FF0u;
    execution->expected[1] = 0xE1A04000u;
    if (s->host.install_hook(execution)) {
        return -41;
    }
    command_valid->target = SEAM_CommandParser_isValidSlashCommand;
    command_valid->replacement = reinterpret_cast<u32>(command_parser_is_valid_slash_command);
    command_valid->expected[0] = 0xE59F0004u;
    command_valid->expected[1] = 0xE5900000u;
    if (s->host.install_hook(command_valid)) {
        return -42;
    }
    command_name->target = SEAM_CommandParser_getCommandName;
    command_name->replacement = reinterpret_cast<u32>(command_parser_get_command_name);
    command_name->expected[0] = 0xE59F1074u;
    command_name->expected[1] = 0xE92D4070u;
    if (s->host.install_hook(command_name)) {
        return -43;
    }
    command_json->target = SEAM_CommandParser_getCommandJson;
    command_json->replacement = reinterpret_cast<u32>(command_parser_get_command_json);
    command_json->expected[0] = 0xE92D41F0u;
    command_json->expected[1] = 0xE24DD040u;
    if (s->host.install_hook(command_json)) {
        return -44;
    }
    command_overload->target = SEAM_CommandOverload_getCallback;
    command_overload->replacement = reinterpret_cast<u32>(command_overload_get_callback);
    command_overload->expected[0] = 0xE2811024u;
    command_overload->expected[1] = 0xE92D4070u;
    if (s->host.install_hook(command_overload)) {
        return -47;
    }
    if (command_origin_clone_install() || block_command_origin_install()) {
        return -90;
    }
    int result = native_json_request_install();
    if (result) {
        return result;
    }
    result = server_commands_install();
    return result ? result : automation::install_client();
}

u32 native_command_execute_original(void *commands, void **origin, void *message, void *error) {
    const u32 result =
        reinterpret_cast<RequestCommandExecutionFn>(state_command_request.trampoline)(commands, origin, message, error);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_command_execution(commands, static_cast<const NativeGstdString *>(message),
                                                       static_cast<const NativeGstdString *>(error), result,
                                                       origin ? *origin : nullptr));
    return result;
}
