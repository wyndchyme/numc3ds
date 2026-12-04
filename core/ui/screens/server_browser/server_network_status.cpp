#include "server_network_status.h"
#include "ui_widgets.h"
#include "ui_localize.h"
#include "ui_layout_math.h"
#include "network/platform/network_access.h"
#include "network/platform/soc_udp_backend.h"
#include "network/invites/invite_session.h"

constinit static UiCachedText text_cache{};

void invite_error_label(char *text, unsigned capacity, InviteSessionError error) {
    struct Message {
        const char *key;
        const char *fallback;
    };
    static constexpr Message messages[] = {
        {"numc3ds.server.inviteUnavailable", "Invite service unavailable"},
        {"numc3ds.server.connectionFailed", "Invite network connection failed"},
        {"numc3ds.server.inviteUnavailable", "Invite service unavailable"},
        {"numc3ds.server.inviteExpired", "Invite expired"},
        {"numc3ds.server.worldFull", "World is full"},
        {"numc3ds.server.invitePeerTimeout", "Could not reach the host"},
        {"numc3ds.server.inviteStartFailed", "Could not start invite networking"},
        {"numc3ds.server.inviteCoordinatorTimeout", "Invite service did not respond"},
        {"numc3ds.server.inviteRelayCredentials", "Could not get relay credentials"},
        {"numc3ds.server.inviteRelayTimeout", "Relay did not respond"},
        {"numc3ds.server.inviteRelayRejected", "Relay refused the connection"},
        {"numc3ds.server.invitePublishFailed", "Could not share connection details"},
        {"numc3ds.server.inviteGameFailed", "Invite connected. Game connection failed."},
    };
    static_assert(sizeof(messages) / sizeof(*messages) == INVITE_ERROR_GAME_CONNECTION + 1);
    const auto &message = messages[error];
    ui_localized_label(text, capacity, message.key, message.fallback);
}

static void hex(char *text, unsigned *length, u32 value) {
    text[(*length)++] = ' ';
    for (int shift = 28; shift >= 0; shift -= 4) {
        text[(*length)++] = "0123456789ABCDEF"[(value >> shift) & 15u];
    }
}

void server_network_status_draw(void *screen) {
    static constexpr Color color = {1, 1, 1, 1};
    char text[80];
    char err_buf[64];
    unsigned length = 0;
    u32 operation = 0;
    s32 error = network_access_error();
    const char *status = network_access_status();
    InviteSessionState invite = invite_session_state();
    if (invite == INVITE_PREPARING || invite == INVITE_CONNECTING) {
        ui_localized_label(err_buf, sizeof(err_buf), "selectServer.connectingInvite", "Connecting to invite...");
        status = err_buf;
        error = 0;
    } else if (invite == INVITE_FAILED) {
        invite_error_label(err_buf, sizeof(err_buf), invite_session_error());
        status = err_buf;
        error = 0;
    }
    if (!*status) {
        error = soc_udp_last_error(&operation);
        if (!error) {
            return;
        }
        ui_localized_label(err_buf, sizeof(err_buf), "selectServer.networkError", "Network error");
        status = err_buf;
    }
    length = ui_copy_utf8(text, 51, status);
    if (error) {
        hex(text, &length, static_cast<u32>(error));
        if (operation) {
            hex(text, &length, operation);
        }
    }
    text[length] = 0;
    ui_cached_text_set(screen, &text_cache, text);
    ui_cached_text_draw(screen, &text_cache, 40, 216, 0.65f, &color);
}

void server_network_status_reset() {
    ui_cached_text_reset(&text_cache);
}
