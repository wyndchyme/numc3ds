#include "network/network_views.h"
#include "detailed_player_list_service.h"
#include "../../internal.h"

enum { DETAIL_CAPACITY = 8192, PLAYER_UUID_OFFSET = 0x11b0, NETWORK_IDENTIFIER_SIZE = 0x20 };

struct TextBuffer {
    char *text;
    unsigned length, capacity;
};

struct PlayerListColor {
    float red, green, blue, alpha;
};
struct NetworkStatus {
    u32 quality, max_bps_low, max_bps_high, average_ping;
    float packet_loss, average_packet_loss;
};
struct DetailedState {
    TextBuffer players, details;
    void *network_handler;
    int ids, uuids, stats, count, ok;
};
struct DetailedVisitor {
    DetailedState *state;
    u32 reserved_04, reserved_08;
    int (*accept)(void *, void *);
};

static int put(TextBuffer *buffer, const char *text) {
    while (text && *text) {
        if (buffer->length + 1 >= buffer->capacity) {
            return 0;
        }
        buffer->text[buffer->length++] = *text++;
    }
    buffer->text[buffer->length] = 0;
    return 1;
}
static int put_char(TextBuffer *buffer, char value) {
    char text[2];
    text[0] = value;
    text[1] = 0;
    return put(buffer, text);
}
static int put_u64(TextBuffer *buffer, unsigned long long value) {
    char text[32];
    reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(text, sizeof(text), "%llu",
                                                                                          value);
    return put(buffer, text);
}
static int put_i64(TextBuffer *buffer, long long value) {
    char text[32];
    reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(text, sizeof(text), "%lld",
                                                                                          value);
    return put(buffer, text);
}
static int put_float(TextBuffer *buffer, float value) {
    char text[32];
    reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(text, sizeof(text), "%.5f",
                                                                                          static_cast<double>(value));
    return put(buffer, text);
}
static int put_json_string(TextBuffer *buffer, const char *text) {
    if (!put_char(buffer, '"')) {
        return 0;
    }
    while (text && *text) {
        unsigned char value = static_cast<unsigned char>(*text++);
        if (value == '"' || value == '\\') {
            if (!put_char(buffer, '\\')) {
                return 0;
            }
            if (!put_char(buffer, static_cast<char>(value))) {
                return 0;
            }
        } else if (value >= 0x20) {
            if (!put_char(buffer, static_cast<char>(value))) {
                return 0;
            }
        }
    }
    return put_char(buffer, '"');
}
static int put_field(TextBuffer *buffer, const char *name) {
    return put_json_string(buffer, name) && put_char(buffer, ':');
}

static int append_player(void *visitor, void *player) {
    DetailedState *state = static_cast<DetailedVisitor *>(visitor)->state;
    char name[48], uuid_text[48];
    u32 uuid = 0;
    u32 identifier[8];
    u32 color_storage[4];
    NetworkStatus status;
    void *peer = nullptr;
    if (!state || !player || !state->ok) {
        return 1;
    }
    entity_name(player, name, sizeof(name));
    reinterpret_cast<void (*)(void *, void *)>(SEAM_formatUuidToStdString)(
        &uuid, static_cast<u8 *>(player) + PLAYER_UUID_OFFSET);
    copy_text(uuid_text, uuid ? reinterpret_cast<const char *>(uuid) : "", sizeof(uuid_text) - 1);
    const u32 *unique_id = reinterpret_cast<const u32 *(*)(void *)>(SEAM_Entity_getUniqueID)(player);
    PlayerListColor player_color =
        reinterpret_cast<PlayerListColor (*)(void *, void *)>(SEAM_Level_getPlayerColor)(nullptr, player);
    cp(color_storage, &player_color, sizeof(player_color));
    unsigned int color = reinterpret_cast<u32 (*)(void *)>(SEAM_Color_toARGB)(color_storage);
    if (state->count && !put(&state->players, ", ")) {
        state->ok = 0;
    }
    if (state->ok && !put(&state->players, name)) {
        state->ok = 0;
    }
    if (state->ok && state->uuids) {
        if (!put(&state->players, ", ") || !put(&state->players, uuid_text)) {
            state->ok = 0;
        }
    }
    if (state->ok && state->ids) {
        if (!put(&state->players, ", ") ||
            !put_i64(&state->players,
                     unique_id
                         ? static_cast<long long>((static_cast<unsigned long long>(unique_id[1]) << 32) | unique_id[0])
                         : 0)) {
            state->ok = 0;
        }
    }
    if (state->count && !put_char(&state->details, ',')) {
        state->ok = 0;
    }
    if (state->ok && !put_char(&state->details, '{')) {
        state->ok = 0;
    }
    if (state->ok && (!put_field(&state->details, "name") || !put_json_string(&state->details, name))) {
        state->ok = 0;
    }
    if (state->ok && (!put(&state->details, ",") || !put_field(&state->details, "uuid") ||
                      !put_json_string(&state->details, uuid_text))) {
        state->ok = 0;
    }
    if (state->ok &&
        (!put(&state->details, ",") || !put_field(&state->details, "randomId") ||
         !put_i64(&state->details, unique_id ? static_cast<long long>(
                                                   (static_cast<unsigned long long>(unique_id[1]) << 32) | unique_id[0])
                                             : 0))) {
        state->ok = 0;
    }
    if (state->ok &&
        (!put(&state->details, ",") || !put_field(&state->details, "color") || !put_u64(&state->details, color))) {
        state->ok = 0;
    }
    if (state->stats && state->network_handler) {
        zero(identifier, sizeof(identifier));
        zero(&status, sizeof(status));
        reinterpret_cast<void (*)(void *, void *)>(SEAM_NetworkIdentifier_copyFromEntity)(identifier, player);
        peer = reinterpret_cast<void *(*)(void *, void *)>(SEAM_NetworkHandler_getPeerForUser)(state->network_handler,
                                                                                               identifier);
        if (peer) {
            reinterpret_cast<void (*)(void *, void *)>(SEAM_RakNetNetworkPeer_getNetworkStatus)(&status, peer);
        }
        if (state->ok && (!put(&state->details, ",") || !put_field(&state->details, "maxbps") ||
                          !put_u64(&state->details, (static_cast<unsigned long long>(status.max_bps_high) << 32) |
                                                        status.max_bps_low))) {
            state->ok = 0;
        }
        if (state->ok && (!put(&state->details, ",") || !put_field(&state->details, "avgping") ||
                          !put_u64(&state->details, status.average_ping))) {
            state->ok = 0;
        }
        if (state->ok && (!put(&state->details, ",") || !put_field(&state->details, "packetloss") ||
                          !put_float(&state->details, status.packet_loss))) {
            state->ok = 0;
        }
        if (state->ok && (!put(&state->details, ",") || !put_field(&state->details, "avgpacketloss") ||
                          !put_float(&state->details, status.average_packet_loss))) {
            state->ok = 0;
        }
    }
    if (state->ok && !put_char(&state->details, '}')) {
        state->ok = 0;
    }
    state->count++;
    if (uuid) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&uuid);
    }
    return 1;
}

int command_collect_detailed_player_list(void *level, void *server_handler, const char *mode,
                                         DetailedPlayerList *result) {
    DetailedState state;
    DetailedVisitor visitor;
    if (!level || !result) {
        return 0;
    }
    zero(result, sizeof(*result));
    zero(&state, sizeof(state));
    zero(&visitor, sizeof(visitor));
    result->players = static_cast<char *>(reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(DETAIL_CAPACITY));
    result->details = static_cast<char *>(reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(DETAIL_CAPACITY));
    if (!result->players || !result->details) {
        command_destroy_detailed_player_list(result);
        return 0;
    }
    state.players.text = result->players;
    state.players.capacity = DETAIL_CAPACITY;
    state.details.text = result->details;
    state.details.capacity = DETAIL_CAPACITY;
    state.ok = 1;
    state.ids = mode && streq(mode, "ids");
    state.uuids = mode && streq(mode, "uuids");
    state.stats = mode && streq(mode, "stats");
    state.network_handler = server_handler ? static_cast<ServerNetworkHandlerView *>(server_handler)->network : nullptr;
    put(&state.details, "###* {\"command\":\"listd\",\"result\":[");
    visitor.state = &state;
    visitor.accept = append_player;
    reinterpret_cast<void (*)(void *, void *)>(SEAM_Level_forEachPlayer)(level, &visitor);
    if (state.ok) {
        state.ok = put(&state.details, "]} *###");
    }
    result->count = state.count;
    if (!state.ok) {
        command_destroy_detailed_player_list(result);
        return 0;
    }
    return 1;
}

void command_destroy_detailed_player_list(DetailedPlayerList *result) {
    if (!result) {
        return;
    }
    if (result->players) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(result->players);
    }
    if (result->details) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(result->details);
    }
    zero(result, sizeof(*result));
}
