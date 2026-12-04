#include "../internal.h"
#include "native_command_context.h"
#include "command_player_list_service.h"
#include "command_feedback.h"
#include "../network/server/server_network_handler.h"
int cmd_list(void *, void *level, void *game, const char *) {
    char out[COMMAND_OUTPUT_CAPACITY];
    int cnt = 0;
    void *handler = server_network_handler_for_game(game);
    if (!handler || !command_collect_player_names(level, out, sizeof(out), &cnt)) {
        return fail_command(command_failed);
    }
    native_command_context_output_int("currentPlayerCount", cnt);
    native_command_context_output_int("maxPlayerCount", server_network_handler_max_players(handler));
    native_command_context_output_string("players", out);
    return 1;
}
