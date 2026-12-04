#include "util/native_tree.h"
#include "game_views.h"
#include "../command_player_list_service.h"
#include "../../internal.h"

enum {
    ROSTER_NODE_NAME = 0x38,
};

using LevelForEachPlayerFn = void (*)(void *, void *);

struct PlayerListState {
    char *out;
    unsigned capacity;
    unsigned length;
    int count;
};

struct PlayerListVisitor {
    PlayerListState *state;
    u32 reserved_04;
    u32 reserved_08;
    int (*accept)(void *, void *);
};

static int append_player(void *visitor, void *player) {
    PlayerListVisitor *closure = static_cast<PlayerListVisitor *>(visitor);
    PlayerListState *state = closure->state;
    char name[48];
    if (!state || !player) {
        return 1;
    }
    entity_name(player, name, sizeof(name));
    if (state->count) {
        append(state->out, state->capacity, &state->length, ", ");
    }
    append(state->out, state->capacity, &state->length, name);
    state->count++;
    return 1;
}

int command_collect_player_names(void *level, char *out, unsigned capacity, int *count) {
    PlayerListState state;
    PlayerListVisitor visitor;
    if (!level || !out || capacity < MAX_TEXT + 1 || !count) {
        return 0;
    }
    out[0] = 0;
    zero(&state, sizeof(state));
    zero(&visitor, sizeof(visitor));
    state.out = out;
    state.capacity = capacity;
    visitor.state = &state;
    visitor.accept = append_player;
    reinterpret_cast<LevelForEachPlayerFn>(SEAM_Level_forEachPlayer)(level, &visitor);
    *count = state.count;
    return 1;
}

static void visit_roster_node(void *node, CommandPlayerNameVisitor visitor, void *context) {
    if (!node) {
        return;
    }
    visit_roster_node(static_cast<NativeTreeNodeView *>(node)->left, visitor, context);
    const char *name = *reinterpret_cast<const char **>(static_cast<u8 *>(node) + ROSTER_NODE_NAME);
    if (name && name[0]) {
        visitor(name, context);
    }
    visit_roster_node(static_cast<NativeTreeNodeView *>(node)->right, visitor, context);
}

void command_visit_player_names(void *level, CommandPlayerNameVisitor visitor, void *context) {
    if (!level || !visitor) {
        return;
    }
    void **player = static_cast<LevelView *>(level)->players_begin;
    void **end = static_cast<LevelView *>(level)->players_end;
    for (; player && player != end; player++) {
        if (*player) {
            char name[48];
            entity_name(*player, name, sizeof(name));
            if (name[0]) {
                visitor(name, context);
            }
        }
    }
    void *header = static_cast<LevelView *>(level)->player_roster;
    if (header) {
        visit_roster_node(static_cast<NativeTreeNodeView *>(header)->parent, visitor, context);
    }
}
