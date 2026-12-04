#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "../network/server/server_network_handler.h"

int cmd_setmaxplayers(void *, void *, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    const char *bound_note = "";
    int requested;
    if (!context || !native_bag_get_int(context->input_bag, "maxPlayers", &requested)) {
        return fail_command(command_failed);
    }
    void *handler = server_network_handler_for_game(game);
    if (!handler) {
        return fail_command(command_failed);
    }
    int applied;
    int result = server_network_handler_set_max_players(handler, requested, &applied);
    if (result == SERVER_PLAYER_LIMIT_FAILED) {
        return fail_command(command_failed);
    }
    if (result > 0) {
        bound_note = "commands.setmaxplayers.success.upperbound";
    } else if (result < 0) {
        bound_note = "commands.setmaxplayers.success.lowerbound";
    }
    native_command_context_output_int("count", applied);
    native_command_context_output_string("boundNote", bound_note);
    return 1;
}
