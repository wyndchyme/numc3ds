#include "execution_trace.h"
#include "../network_debug.h"
#include "../../core/commands/server/server_commands.h"
#include "../../core/commands/server/server_command_definitions.h"
#include "../../core/commands/command_origin_vtable.h"
#include "../../core/commands/command_origin_access.h"
#include "../../core/util/native_json.h"
#include <string_view>

bool diagnostic_command_json_begin(void *json, void *origin) {
    static void *previous;
    static u32 last_report;
    const u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (json == previous && static_cast<u32>(now - last_report) < 1000) {
        return false;
    }
    if (!net_log_open(NET_LOG_INFO, "command", "json_begin")) {
        return false;
    }
    previous = json;
    last_report = now;
    net_log_text("name", native_json_string(native_json_member(json, "name")));
    net_log_text("overload", native_json_string(native_json_member(json, "overload")));
    int position[3];
    if (native_command_origin_block_position(origin, position)) {
        net_log_signed("x", position[0]);
        net_log_signed("y", position[1]);
        net_log_signed("z", position[2]);
    }
    net_log_close();
    return true;
}

void diagnostic_command_json_end(u32 result, const NativeGstdString *error) {
    if (net_log_open(NET_LOG_INFO, "command", "json_end")) {
        net_log_hex("result", result);
        net_log_native_text("error", error);
        net_log_close();
    }
}

void diagnostic_command_execution(void *commands, const NativeGstdString *message, const NativeGstdString *error,
                                  u32 result, void *origin) {
    if (net_log_open(NET_LOG_INFO, "command", "execution")) {
        void *parser = commands ? static_cast<void **>(commands)[2] : nullptr;
        net_log_hex("parser", reinterpret_cast<u32>(parser));
        net_log_flag("remote", server_commands_active(parser));
        net_log_hex("result", result);
        net_log_native_text("text", message);
        net_log_native_text("error", error);
        net_log_close();
    }
    if (static_cast<u8>(result) == 1 || !origin || !net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    void *parser = commands ? static_cast<void **>(commands)[2] : nullptr;
    const auto *definitions = server_command_definitions(parser);
    const char *bytes;
    u32 length;
    if (!definitions || !message || !native_string_view(message, &bytes, &length)) {
        return;
    }
    auto name = std::string_view(bytes, length);
    const auto begin = name.find_first_not_of(" /\t\r\n");
    if (begin == std::string_view::npos) {
        return;
    }
    name.remove_prefix(begin);
    name = name.substr(0, name.find_first_of(" \t\r\n"));
    char key[128];
    if (name.size() >= sizeof(key)) {
        return;
    }
    cp(key, name.data(), name.size());
    key[name.size()] = 0;
    const auto *version = server_commands::get_command(*definitions, name);
    const auto *command = version ? reinterpret_cast<const NativeCommand *>(version->native.object) : nullptr;
    auto **vtable = *static_cast<void ***>(origin);
    const auto permission = reinterpret_cast<u32 (*)(void *)>(vtable[COMMAND_ORIGIN_VTBL_PERMISSION])(origin);
    if (net_log_open(NET_LOG_INFO, "command", "rejected-definition")) {
        net_log_text("name", key);
        net_log_flag("registered", command != nullptr);
        net_log_dec("originPermission", permission);
        if (command) {
            net_log_dec("requiredPermission", command->permission);
            net_log_flag("hidden", command->is_hidden);
            net_log_flag("edu", command->requires_edu);
            net_log_dec("overloads", (command->overloads.end - command->overloads.begin) / sizeof(NativeSharedCommand));
        }
        net_log_close();
    }
}

void diagnostic_command_definitions(const server_commands::Definitions &definitions, bool valid) {
    if (net_log_open(NET_LOG_INFO, "command", "definitions")) {
        net_log_flag("valid", valid);
        net_log_dec("commands", static_cast<u32>(definitions.commands.size()));
        net_log_dec("aliases", static_cast<u32>(definitions.aliases.size()));
        net_log_dec("enums", static_cast<u32>(definitions.enums.size()));
        net_log_close();
    }
}
