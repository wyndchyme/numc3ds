#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "detailed_player_list_service.h"
#include "../network/server/server_network_handler.h"

int cmd_listd(void *, void *level, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    const char *mode = context ? native_bag_get_string(context->input_bag, "details") : nullptr;
    void *handler = server_network_handler_for_game(game);
    DetailedPlayerList result;
    if (!handler || !command_collect_detailed_player_list(level, handler, mode, &result)) {
        return fail_command(command_failed);
    }
    native_command_context_output_int("currentPlayerCount", result.count);
    native_command_context_output_int("maxPlayerCount", server_network_handler_max_players(handler));
    native_command_context_output_string("players", result.players);
    native_command_context_output_string("details", result.details);
    command_destroy_detailed_player_list(&result);
    return 1;
}
