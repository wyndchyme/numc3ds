#include "game_views.h"
#include "connection_failure.h"
#include "connection_progress.h"
#include "ui/screens/server_browser/server_network_status.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

using StringInitFn = void (*)(u32 *, const char *, void *);
using StringDestroyFn = void (*)(u32 *);
using DisconnectScreenFn = void (*)(void *, const u32 *, const u32 *, const u32 *);

constinit static NuMC3DS_Hook failure_hook{};
constinit static InviteSessionError invite_override{};

void connection_failure_show_for_game(void *game, InviteSessionError invite_error) {
    void *chooser = static_cast<MinecraftGameView *>(game)->screen_chooser;
    u32 allocator = 0;
    StringInitFn init = reinterpret_cast<StringInitFn>(SEAM_gstd_string_init);
    StringDestroyFn destroy = reinterpret_cast<StringDestroyFn>(SEAM_StrDtor);
    u32 title;
    init(&title, "", &allocator);
    u32 message;
    char reason[96];
    if (invite_error != INVITE_ERROR_NONE) {
        invite_error_label(reason, sizeof(reason), invite_error);
    }
    init(&message, invite_error == INVITE_ERROR_NONE ? "connect.failed" : reason, &allocator);
    u32 parameter;
    init(&parameter, "", &allocator);
    connection_progress_fail();
    reinterpret_cast<DisconnectScreenFn>(SEAM_ScreenChooser_setDisconnectScreen)(chooser, &title, &message, &parameter);
    destroy(&parameter);
    destroy(&message);
    destroy(&title);
}

InviteSessionError connection_failure_invite_override() {
    return invite_override;
}

static void on_unable_to_connect(void *handler) {
    connection_progress_fail();
    const auto previous = invite_override;
    if (invite_session_game_connection_failed()) {
        invite_override = INVITE_ERROR_GAME_CONNECTION;
    }
    reinterpret_cast<void (*)(void *)>(failure_hook.trampoline)(handler);
    invite_override = previous;
}

int connection_failure_install() {
    zero(&failure_hook, sizeof(failure_hook));
    failure_hook.target = SEAM_ClientNetworkHandler_onUnableToConnect;
    failure_hook.replacement = reinterpret_cast<u32>(on_unable_to_connect);
    failure_hook.expected[0] = 0xE92D40F0u;
    failure_hook.expected[1] = 0xE24DD01Cu;
    return s->host.install_hook(&failure_hook);
}
