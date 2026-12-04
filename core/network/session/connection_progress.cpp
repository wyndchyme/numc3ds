#include "../../../diagnostics/network/session_trace.h"
#include "../../../diagnostics/progress_trace.h"
#include "../../../diagnostics/world_join_trace.h"
#include "connection_progress.h"
#include "connection_failure.h"
#include "../../resourcepack/server_pack_session.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

struct ConnectionProgressView {
    u8 reserved00[8];
    void *game;
};

static_assert(offsetof(ConnectionProgressView, game) == 8, "ConnectionProgressView.game");
static_assert(sizeof(ConnectionProgressView) == 12, "ConnectionProgressView prefix");

using ProgressStatusFn = int (*)(void *);
using GamePlayerFn = void *(*)(void *);

constinit static NuMC3DS_Hook status_hook{};
constinit static int connection_failed{};
constinit static int failure_pending{};
constinit static InviteSessionError pending_invite_error{};
static int last_status = -1;

void connection_progress_reset() {
    server_pack_session_clear_failure();
    connection_failed = 0;
    failure_pending = 0;
    pending_invite_error = INVITE_ERROR_NONE;
    last_status = -1;
}

void connection_progress_begin() {
    connection_progress_reset();
    world_join_trace_begin();
    progress_trace("connection", "begin", "", 0, 0, 0);
    progress_trace_flush();
}

void connection_progress_fail() {
    progress_trace("connection", "failed", "", 0, 0, -1);
    connection_failed = 1;
}

void connection_progress_abort(InviteSessionError invite_error) {
    connection_failed = 1;
    failure_pending = 1;
    pending_invite_error = invite_error;
}

static int on_connection_progress_status(void *handler) {
    ProgressStatusFn original = reinterpret_cast<ProgressStatusFn>(status_hook.trampoline);
    void *game;
    int status;
    game = static_cast<ConnectionProgressView *>(handler)->game;
    if (failure_pending) {
        failure_pending = 0;
        const auto error = pending_invite_error;
        pending_invite_error = INVITE_ERROR_NONE;
        connection_failure_show_for_game(game, error);
        return 32;
    }
    if (reinterpret_cast<GamePlayerFn>(SEAM_Player_getPlayer)(game)) {
        status = original(handler);
    } else {
        status = connection_failed ? 32 : 0;
    }
    if (status != last_status) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_connection_progress_connection_progress(status));
        last_status = status;
        progress_trace("connection", "status", "", status, 0, 0);
        progress_trace_flush();
    }
    world_join_trace_progress(status);
    return status;
}

int connection_progress_install() {
    int result = connection_failure_install();
    if (result) {
        return result;
    }
    result = world_join_trace_install();
    if (result) {
        return result;
    }
    zero(&status_hook, sizeof(status_hook));
    status_hook.target = SEAM_ClientNetworkHandler_setConnectionStatus;
    status_hook.replacement = reinterpret_cast<u32>(on_connection_progress_status);
    status_hook.expected[0] = 0xE92D4010u;
    status_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&status_hook);
}
