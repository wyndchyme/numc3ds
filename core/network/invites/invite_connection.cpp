#include "invite_connection.h"
#include <cstddef>
#include "invite_session.h"
#include "../session/connection_progress.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

#include "../session/connection_route.h"

struct PendingConnection {
    void *handler;
    InviteConnectionContinueFn resume;
    ConnectionRoute remote;
    ConnectionRoute local;
};

constinit static PendingConnection pending{};
constinit static NuMC3DS_Hook update_hook{};

static void copy_route(ConnectionRoute *destination, const void *source) {
    const ConnectionRoute *route = static_cast<const ConnectionRoute *>(source);
    *destination = *route;
    destination->host.handle = 0;
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&destination->host, &route->host);
    for (u32 index = 0; index < 4; index++) {
        destination->strings[index].handle = 0;
        reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&destination->strings[index],
                                                                                     &route->strings[index]);
    }
}

static void destroy_route(ConnectionRoute *route) {
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&route->host);
    for (u32 index = 0; index < 4; index++) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&route->strings[index]);
    }
}

void invite_connection_cancel() {
    if (!pending.handler) {
        return;
    }
    pending.handler = nullptr;
    invite_session_stop();
    destroy_route(&pending.remote);
    destroy_route(&pending.local);
    zero(&pending, sizeof(pending));
}

int invite_connection_begin(const char *code, void *handler, const void *remote, const void *local,
                            InviteConnectionContinueFn resume) {
    if (pending.handler || !handler || !remote || !local || !resume || !invite_session_join(code)) {
        return 0;
    }
    copy_route(&pending.remote, remote);
    copy_route(&pending.local, local);
    pending.resume = resume;
    pending.handler = handler;
    return 1;
}

static void on_update(void *handler) {
    if (handler == pending.handler) {
        InviteSessionState state = invite_session_state();
        if (state == INVITE_READY) {
            PendingConnection ready = pending;
            zero(&pending, sizeof(pending));
            int connected = ready.resume(handler, reinterpret_cast<short *>(&ready.remote), &ready.local);
            destroy_route(&ready.remote);
            destroy_route(&ready.local);
            if (!connected) {
                invite_session_game_connection_failed();
                connection_progress_abort(INVITE_ERROR_GAME_CONNECTION);
            }
        } else if (state == INVITE_IDLE || state == INVITE_FAILED || state == INVITE_STOPPING) {
            invite_connection_cancel();
            connection_progress_abort(invite_session_error());
        }
    }
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(handler);
}

int invite_connection_install() {
    return hook_install_layer_pair(&update_hook, SEAM_NetworkHandler_update, on_update, 0xE92D4070u, 0xE1A05000u);
}
