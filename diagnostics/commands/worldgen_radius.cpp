#include "../../core/commands/native_property_bag.h"
#include "../../core/commands/native_command_context.h"
#include "../../core/game_views.h"
#include "../../core/settings/render_distance.h"
#include "../../core/seams.h"
#include "../../core/internal.h"

namespace {

constexpr unsigned kPlayerPrimaryChunkSourceOffset = 0x11E4;
constexpr unsigned kPlayerChunkSourceRadiusOffset = 0x9C;
constexpr int kChunkRadiusBaseBlocks = 32;
constexpr int kBlocksPerChunk = 16;
constexpr int kMaximumExtraChunks = 3;

struct ActiveWorldgenRadius {
    void *level;
    void *player;
    void *source;
    int original_player_radius;
    int applied_player_radius;
};

constinit ActiveWorldgenRadius active_radius{};

int chunk_source_player_radius(const void *source, int *player_radius) {
    const int source_radius =
        *reinterpret_cast<const int *>(static_cast<const u8 *>(source) + kPlayerChunkSourceRadiusOffset);
    if (source_radius < kChunkRadiusBaseBlocks + kBlocksPerChunk) {
        return 0;
    }
    const int adjusted_radius = source_radius - kChunkRadiusBaseBlocks;
    if (adjusted_radius % kBlocksPerChunk != 0) {
        return 0;
    }
    *player_radius = adjusted_radius / kBlocksPerChunk;
    return *player_radius <= render_distance_maximum() + 1;
}

void clear_active_radius() {
    active_radius = {};
}

}  // namespace

int cmd_wgen(void *player, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int extra_chunks;
    if (!player || !level || !context || !context->input_bag ||
        !native_bag_get_int(context->input_bag, "extra_chunks", &extra_chunks)) {
        return fail_syntax();
    }
    if (extra_chunks < 0 || extra_chunks > kMaximumExtraChunks) {
        return fail_number_too_big(extra_chunks, kMaximumExtraChunks);
    }

    void *source = *reinterpret_cast<void **>(static_cast<u8 *>(player) + kPlayerPrimaryChunkSourceOffset);
    if (!source) {
        return fail_command("The player chunk source is not ready.");
    }

    bool same_session =
        active_radius.level == level && active_radius.player == player && active_radius.source == source;
    if (same_session) {
        int current_radius;
        if (!chunk_source_player_radius(source, &current_radius) ||
            current_radius != active_radius.applied_player_radius) {
            clear_active_radius();
            same_session = false;
        }
    }
    if (extra_chunks == 0) {
        if (!same_session) {
            clear_active_radius();
            result_text("No temporary generation radius is active.");
            return 1;
        }
        reinterpret_cast<void (*)(void *, u32)>(SEAM_Player_setChunkRadius)(
            player, static_cast<u32>(active_radius.original_player_radius));
        clear_active_radius();
        result_text("Restored the previous generation radius.");
        return 1;
    }

    int original_radius;
    if (same_session) {
        original_radius = active_radius.original_player_radius;
    } else {
        if (!chunk_source_player_radius(source, &original_radius)) {
            clear_active_radius();
            return fail_command("The current generation radius is invalid.");
        }
        active_radius = {level, player, source, original_radius, original_radius};
    }

    const int requested_radius = original_radius + extra_chunks;
    if (requested_radius > render_distance_maximum() + 4) {
        if (!same_session) {
            clear_active_radius();
        }
        return fail_number_too_big(requested_radius, render_distance_maximum() + 4);
    }

    active_radius.applied_player_radius = requested_radius;
    reinterpret_cast<void (*)(void *, u32)>(SEAM_Player_setChunkRadius)(player, static_cast<u32>(requested_radius));
    char message[96];
    unsigned length = 0;
    message[0] = 0;
    append(message, sizeof(message), &length, "Extended generation radius by ");
    append_int(message, sizeof(message), &length, extra_chunks);
    append(message, sizeof(message), &length, " chunks. Run /wgen 0 to restore.");
    result_text(message);
    return 1;
}
