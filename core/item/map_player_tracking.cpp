#include "game_views.h"
#include "map_player_tracking.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"
#include "../network/protocol/player_list_native.h"
#include "../network/session/transport_selector.h"
#include "../util/native_tree.h"
#include "../util/string_util.h"

using TrackPlayerFn = int (*)(void *, void *);
using LevelFetchEntityFn = void *(*)(void *, u32, u32, u32, u32);

enum {
    ENTITY_TYPE_SLOT = 0x1D4 / sizeof(void *),
    ENTITY_TYPE_PLAYER = 0x13F,
};

static int roster_has(const NativePlayerListNode *node, const u8 *uuid) {
    while (node) {
        if (bytes_equal(node->uuid, uuid, sizeof(node->uuid))) {
            return 1;
        }
        if (roster_has(static_cast<const NativePlayerListNode *>(node->node.left), uuid)) {
            return 1;
        }
        node = static_cast<const NativePlayerListNode *>(node->node.right);
    }
    return 0;
}

/* servers spawn holograms and NPCs as players and take them off the player list
   straight away, only players still on the list get a map marker */
static int is_listed_player(void *player) {
    void *game = s->host.minecraft_game;
    if (!game || player == reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game)) {
        return 1;
    }
    const auto *level = static_cast<const LevelView *>(static_cast<EntityView *>(player)->level);
    const auto *header = level ? static_cast<const NativeTreeNodeView *>(level->player_roster) : nullptr;
    if (!header || !level->player_roster_count) {
        return 1;
    }
    return roster_has(static_cast<const NativePlayerListNode *>(header->parent),
                      static_cast<PlayerView *>(player)->uuid);
}

/* returns 1 to keep Level::forEachPlayer going */
static int track_player(void *functor, void *player) {
    if (transport_selector_kind() == TRANSPORT_IP && player && !is_listed_player(player)) {
        return 1;
    }
    return reinterpret_cast<TrackPlayerFn>(SEAM_MapItemSavedData_trackPlayerInvoker)(functor, player);
}

/* a player can be tracked between its player-list Add and Remove when those arrive in different
   frames, reporting it as gone makes the native update drop its marker */
static void *fetch_tracked_entity(void *level, u32 padding, u32 id_low, u32 id_high, u32 removed) {
    void *entity = reinterpret_cast<LevelFetchEntityFn>(SEAM_Level_fetchEntity)(level, padding, id_low, id_high,
                                                                               removed);
    if (entity && transport_selector_kind() == TRANSPORT_IP &&
        reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(entity))[ENTITY_TYPE_SLOT])(entity) ==
            ENTITY_TYPE_PLAYER &&
        !is_listed_player(entity)) {
        return nullptr;
    }
    return entity;
}

int map_player_tracking_install() {
    int result = hook_manager_patch_pointer(SEAM_MapItemSavedData_trackPlayerInvokerLiteral,
                                            SEAM_MapItemSavedData_trackPlayerInvoker,
                                            reinterpret_cast<u32>(track_player));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_MapItemSavedData_trackedEntityFetchCall, 0xEB0FE8EBu,
                                   reinterpret_cast<u32>(fetch_tracked_entity));
}
