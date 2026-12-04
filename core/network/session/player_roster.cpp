#include "../../game_views.h"
#include "../../skin/skin_native_views.h"
#include "../protocol/player_list_native.h"
#include "player_roster.h"
#include "internal.h"
#include "state.h"

struct RosterBuilder {
    PlayerRoster roster;
    void *repository;
};

static void resolve_texture(RosterBuilder *builder, PlayerRosterEntry *entry, const void *skin_name, void *skin) {
    if (!skin && builder->repository && skin_name && *static_cast<const char *const *>(skin_name) &&
        (*static_cast<const char *const *>(skin_name))[0]) {
        skin = reinterpret_cast<void *(*)(void *, const void *)>(SEAM_SkinRepository_getSkin)(builder->repository,
                                                                                              skin_name);
    }
    if (skin) {
        const SkinNativeView *view = static_cast<const SkinNativeView *>(skin);
        const char *path = view->texture_path;
        if (path) {
            copy_text(entry->texture, path, sizeof(entry->texture) - 1);
            entry->resource_type = view->resource_type;
        }
    }
}

static void append_local_player(RosterBuilder *builder, PlayerView *player) {
    PlayerRosterEntry *entry = &builder->roster.entries[builder->roster.count++];
    cp(entry->uuid, player->uuid, sizeof(entry->uuid));
    entity_name(player, entry->name, sizeof(entry->name));
    void *skin = builder->repository
                     ? reinterpret_cast<void *(*)(void *)>(SEAM_SkinRepository_getCurrentSkin)(builder->repository)
                     : nullptr;
    resolve_texture(builder, entry, &player->skin_name, skin);
}

static void append_roster_node(RosterBuilder *builder, const NativePlayerListNode *node, const PlayerView *local) {
    if (!node) {
        return;
    }
    append_roster_node(builder, static_cast<const NativePlayerListNode *>(node->node.left), local);
    if (!local || !bytes_equal(node->uuid, local->uuid, sizeof(node->uuid))) {
        PlayerRosterEntry *entry = &builder->roster.entries[builder->roster.count++];
        cp(entry->uuid, node->uuid, sizeof(entry->uuid));
        const char *name = reinterpret_cast<const char *>(node->entry.name.handle);
        copy_text(entry->name, name ? name : "", sizeof(entry->name) - 1);
        resolve_texture(builder, entry, &node->entry.resolved_skin_id, nullptr);
    }
    append_roster_node(builder, static_cast<const NativePlayerListNode *>(node->node.right), local);
}

void player_roster_release(PlayerRoster *roster) {
    if (roster->entries) {
        s->host.heap_free(roster->entries);
    }
    zero(roster, sizeof(*roster));
}

int player_roster_refresh(PlayerRoster *roster, void *game, void *client) {
    const auto *level =
        client ? static_cast<const LevelView *>(reinterpret_cast<GetLevel>(SEAM_ClientInstance_getLevel)(client))
               : nullptr;
    auto *local = level && game ? static_cast<PlayerView *>(reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer)(game))
                                : nullptr;
    const auto *header = level ? static_cast<const NativeTreeNodeView *>(level->player_roster) : nullptr;
    const u32 network_count = level ? level->player_roster_count : 0;
    if (network_count >= 0x7FFFFFFFu / sizeof(PlayerRosterEntry)) {
        return -1;
    }
    RosterBuilder builder{};
    const u32 roster_bytes = (network_count + 1) * sizeof(PlayerRosterEntry);
    builder.roster.entries = static_cast<PlayerRosterEntry *>(s->host.heap_alloc(roster_bytes));
    if (!builder.roster.entries) {
        return -1;
    }
    zero(builder.roster.entries, roster_bytes);
    builder.repository =
        game ? reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getSkinRepository)(game) : nullptr;

    if (local) {
        append_local_player(&builder, local);
    }
    if (header) {
        append_roster_node(&builder, static_cast<const NativePlayerListNode *>(header->parent), local);
    }

    int changed = roster->count != builder.roster.count ||
                  !bytes_equal(roster->entries, builder.roster.entries, roster->count * sizeof(PlayerRosterEntry));
    if (changed) {
        player_roster_release(roster);
        *roster = builder.roster;
    } else {
        player_roster_release(&builder.roster);
    }
    return changed;
}
