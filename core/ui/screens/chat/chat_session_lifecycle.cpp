#include "../../../../diagnostics/ui/session_trace.h"
#include "chat_session_lifecycle.h"
#include "chat_ui.h"
#include "internal.h"
#include "skin/remote_skin_service.h"
#include "resourcepack/server_pack_session.h"
#include "resourcepack/world_pack_service.h"
#include "resourcepack/global_resources.h"
#include "../../../../diagnostics/commands/command_test_runner.h"
#include "network/session/world_session_lifecycle.h"
#include "commands/server/server_commands.h"
#include "settings/gui_layout.h"

#include "diagnostics/network_debug.h"

constinit static NuMC3DS_Hook state_chat_session_end{};

using MinecraftGameLeaveGameFn = void (*)(void *, int);

static void on_leave_game(void *game, int exit_session) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_chat_session_lifecycle_leave_game(
                                            reinterpret_cast<u32>(game), static_cast<u32>(exit_session),
                                            reinterpret_cast<u32>(__builtin_return_address(0))));
    world_session_lifecycle_leave(game);
    server_pack_session_reset();
    command_testall_reset();
    global_resources_restore(game);
    (reinterpret_cast<MinecraftGameLeaveGameFn>(state_chat_session_end.trampoline))(game, exit_session);
    server_commands_reset();
    world_pack_service_leave(game);
    global_resources_restore(game);
    chat_ui_flush_session();
    remote_skin_service_reset();
    gui_layout_server_reset(); /* the server's GUI Layout lasts one session */
}

int chat_session_lifecycle_install_hook() {
    state_chat_session_end.target = SEAM_MinecraftGame_leaveGame;
    state_chat_session_end.replacement = reinterpret_cast<u32>(on_leave_game);
    state_chat_session_end.expected[0] = 0xE92D40F0u;
    state_chat_session_end.expected[1] = 0xE24DD014u;
    return s->host.install_hook(&state_chat_session_end) ? -35 : 0;
}
