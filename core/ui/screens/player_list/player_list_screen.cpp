#include "ui_heap.h"
#include "player_list_screen.h"
#include "network/session/player_roster.h"
#include "ui_readonly_list.h"
#include "state.h"
#include "network/invites/invite_session.h"
#include "network/session/ip_host_service.h"
#include "../server_browser/server_network_status.h"
#include "ui_localize.h"
#include "util/string_util.h"

struct PlayerList {
    PlayerRoster roster;
    char action_label[80];
};

static int refresh_players(void *context, void *game, void *client) {
    return player_roster_refresh(&(static_cast<PlayerList *>(context))->roster, game, client);
}

static unsigned player_count(void *context) {
    return (static_cast<PlayerList *>(context))->roster.count;
}

static void player_item(void *context, unsigned index, UiReadonlyListItem *item) {
    PlayerRoster *roster = &(static_cast<PlayerList *>(context))->roster;
    PlayerRosterEntry *entry = &roster->entries[index];
    cp(item->identity, entry->uuid, sizeof(item->identity));
    item->label = entry->name;
    item->texture = entry->texture;
    item->resource_type = entry->resource_type;
    item->icon = UiRect{8, 8, 8, 8};
    item->overlay = UiRect{40, 8, 8, 8};
}

static void release_players(void *context) {
    player_roster_release(&(static_cast<PlayerList *>(context))->roster);
    ui_heap_free(context);
}

static const char *invite_label(void *context) {
    PlayerList *list = static_cast<PlayerList *>(context);
    InviteSessionState state = invite_session_state();
    const char *code = invite_session_code();
    if (state == INVITE_READY && *code) {
        ui_localized_label(list->action_label, sizeof(list->action_label), "menu.newInvite", "New invite: ");
        append_text_checked(list->action_label, sizeof(list->action_label), code);
    } else if (state == INVITE_PREPARING || state == INVITE_CONNECTING || state == INVITE_STOPPING) {
        ui_localized_label(list->action_label, sizeof(list->action_label), "menu.creatingInvite", "Creating invite...");
    } else if (state == INVITE_FAILED) {
        char reason[64];
        invite_error_label(reason, sizeof(reason), invite_session_error());
        const char *arguments[] = {reason};
        ui_localized_format(list->action_label, sizeof(list->action_label), "menu.inviteRetryReason", "%s. Retry",
                            arguments, 1);
    } else {
        ui_localized_label(list->action_label, sizeof(list->action_label), "menu.createInvite", "Create invite");
    }
    return list->action_label;
}

static int invite_enabled(void *) {
    InviteSessionState state = invite_session_state();
    return ip_host_service_invite_capacity() &&
           (state == INVITE_IDLE || state == INVITE_FAILED || state == INVITE_READY);
}

static void invite_pressed(void *, void *) {
    invite_session_host();
}

int player_list_screen_show(void *parent) {
    PlayerList *roster = static_cast<PlayerList *>(ui_heap_alloc(sizeof(*roster)));
    UiReadonlyListSource source;
    if (!roster) {
        return 0;
    }
    zero(roster, sizeof(*roster));
    source.context = roster;
    source.refresh = refresh_players;
    source.count = player_count;
    source.item = player_item;
    source.release = release_players;
    UiReadonlyListAction action = {roster, invite_label, invite_enabled, invite_pressed};
    if (!ui_readonly_list_show_with_action(parent, "menu.players", &source,
                                           ip_host_service_invite_capacity() ? &action : nullptr)) {
        release_players(roster);
        return 0;
    }
    return 1;
}
