#include "server_commands.h"
#include "server_command_definitions.h"
#include "client_command_registration.h"
#include "../native_output.h"
#include "../native_selector_registry.h"
#include "../../hook_manager.h"
#include "../../network/network_views.h"
#include "../../state.h"
#include "../../internal.h"
#include "../../runtime/cpp_environment.h"
#include "../../../diagnostics/text_log.h"
#include "../../../diagnostics/commands/execution_trace.h"
#include "../../../diagnostics/network_debug.h"
#include <exception>

namespace {

constinit NuMC3DS_Hook lookup_hook{}, packet_hook{}, setup_hook{};
constinit std::unique_ptr<server_commands::Definitions> definitions;
constinit void *server_parser{};

struct AvailableCommandsPacketView {
    u8 reserved00[8];
    NativeGstdString commands;
    NativeGstdString enums;
};
static_assert(sizeof(AvailableCommandsPacketView) == 0x10);

void setup(void *owner, const NativeGstdString *commands, const NativeGstdString *) {
    void *command_system =
        owner ? *reinterpret_cast<void **>(static_cast<u8 *>(owner) + SEAM_StorageOwner_commandsOffset) : nullptr;
    void *parser = command_system ? reinterpret_cast<void **>(command_system)[2] : nullptr;
    if (!parser || !commands) {
        return;
    }
    try {
        auto loaded = std::make_unique<server_commands::Definitions>();
        loaded->next_enum = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(parser) + 0x14);
        const bool valid = native_selector_registry_load() && server_commands::load_definitions(*loaded, *commands) &&
                           server_commands::register_client_commands(*loaded, parser);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_command_definitions(*loaded, valid));
        server_parser = parser;
        if (!valid) {
            loaded = std::make_unique<server_commands::Definitions>();
        }
        definitions = std::move(loaded);
        diagnostic_text("NuMC3DS server commands: ", valid ? "loaded" : "invalid definitions");
    } catch (const std::exception &error) {
        server_parser = parser;
        definitions.reset();
        diagnostic_text("NuMC3DS server commands failed: ", error.what());
    }
}

void handle_packet(void *packet, void *identifier, void *handler) {
    auto **vtable = handler ? *static_cast<void ***>(handler) : nullptr;
    if (!vtable ||
        reinterpret_cast<u32>(vtable[0x14c / sizeof(void *)]) != SEAM_ClientNetworkHandler_handleAvailableCommands) {
        reinterpret_cast<void (*)(void *, void *, void *)>(packet_hook.trampoline)(packet, identifier, handler);
        return;
    }
    void *client = static_cast<ClientNetworkHandlerView *>(handler)->client;
    void *owner = client
                      ? *reinterpret_cast<void **>(static_cast<u8 *>(client) + SEAM_ClientInstance_storageOwnerOffset)
                      : nullptr;
    const auto *available = static_cast<const AvailableCommandsPacketView *>(packet);
    reinterpret_cast<void (*)(void *, const NativeGstdString *, const NativeGstdString *)>(
        SEAM_Minecraft_setupServerCommands)(owner, &available->commands, &available->enums);
}

u32 result_at(u32 address) {
    const auto *bytes = reinterpret_cast<const u8 *>(address);
    return bytes[0] | (static_cast<u32>(bytes[1]) << 8) | (static_cast<u32>(bytes[2]) << 16) |
           (static_cast<u32>(bytes[3]) << 24);
}

u32 get_command(void *parser, const NativeGstdString *name, unsigned version, NativeSharedCommand *out) {
    if (!server_commands_active(parser)) {
        return reinterpret_cast<u32 (*)(void *, const NativeGstdString *, unsigned, NativeSharedCommand *)>(
            lookup_hook.trampoline)(parser, name, version, out);
    }
    const auto *command =
        definitions && name && name->handle
            ? server_commands::get_command(*definitions, reinterpret_cast<const char *>(name->handle), version)
            : nullptr;
    if (!command) {
        if (definitions && name && name->handle &&
            server_commands::get_command(*definitions, reinterpret_cast<const char *>(name->handle))) {
            return result_at(SEAM_CommandResult_invalidVersion);
        }
        return native_command_result_not_found();
    }
    reinterpret_cast<void (*)(NativeSharedCommand *, u32, u32)>(SEAM_CommandShared_assign)(out, command->native.control,
                                                                                           command->native.object);
    return command == server_commands::get_command(*definitions, reinterpret_cast<const char *>(name->handle))
               ? native_command_result_success()
               : result_at(SEAM_CommandResult_olderVersion);
}

}  // namespace

bool server_commands_active(void *parser) {
    return parser && parser == server_parser;
}

const server_commands::Definitions *server_command_definitions(void *parser) {
    return server_commands_active(parser) ? definitions.get() : nullptr;
}

void server_commands_reset() {
    server_parser = nullptr;
    definitions.reset();
}

int server_commands_install() {
    cpp_environment_initialize();
    setup_hook.target = SEAM_Minecraft_setupServerCommands;
    setup_hook.replacement = reinterpret_cast<u32>(setup);
    setup_hook.expected[0] = 0xE92D4070u;
    setup_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&setup_hook)) {
        return -1;
    }
    lookup_hook.target = SEAM_CommandParser_getCommand;
    lookup_hook.replacement = reinterpret_cast<u32>(get_command);
    lookup_hook.expected[0] = 0xE92D47F0u;
    lookup_hook.expected[1] = 0xE1A06000u;
    if (s->host.install_hook(&lookup_hook)) {
        return -2;
    }
    packet_hook.target = SEAM_AvailableCommandsPacket_handle;
    packet_hook.replacement = reinterpret_cast<u32>(handle_packet);
    packet_hook.expected[0] = 0xE1A03002u;
    packet_hook.expected[1] = 0xE1A02000u;
    return s->host.install_hook(&packet_hook);
}
