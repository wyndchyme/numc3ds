#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "entity_classification.h"
#include "../network/server/server_network_handler.h"

int cmd_transferserver(void *player, void *, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    u32 identifier[8];
    if (!player || !command_entity_is_player(player)) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    if (!context) {
        return fail_command(command_failed);
    }
    const char *address = native_bag_get_string(context->input_bag, "server");
    int port;
    if (!address || !native_bag_get_int(context->input_bag, "port", &port)) {
        return fail_command(command_failed);
    }
    if (!address[0]) {
        return fail_command_localized("commands.wsserver.invalid.url");
    }
    if (static_cast<u32>(port) > 65535u) {
        return fail_command_localized("commands.transferserver.invalid.port");
    }
    void *handler = server_network_handler_for_game(game);
    if (!handler) {
        return fail_command(command_failed);
    }
    reinterpret_cast<void (*)(void *, void *)>(SEAM_NetworkIdentifier_copyFromEntity)(identifier, player);
    if (!server_network_handler_on_transfer_request(handler, identifier, address, port)) {
        return fail_command(command_failed);
    }
    return 1;
}
