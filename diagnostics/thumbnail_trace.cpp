#include "thumbnail_trace.h"
#include "sd_logger.h"
#include "network_debug.h"
#include "../core/game_views.h"
#include "../core/state.h"
#include "../core/render/render_camera_view.h"
#include <bit>

struct ThumbnailRenderQueue {
    u32 begin;
    u32 end;
    u32 capacity;
};

struct ThumbnailCameraView {
    u8 reserved00[0x3C];
    ThumbnailRenderQueue queues[13];
};

static_assert(offsetof(ThumbnailCameraView, queues) == 0x3C);
static_assert(sizeof(ThumbnailRenderQueue) == 12);

void thumbnail_trace(const char *stage, int pending, int ready, const char *world, int result) {
    if (!sd_logger_enabled() || !net_log_open(NET_LOG_INFO, "world-thumbnail", stage)) {
        return;
    }
    net_log_flag("pending", pending);
    net_log_flag("ready", ready);
    net_log_text("world", world ? world : "");
    net_log_flag("result", result);
    const auto *game = static_cast<const MinecraftGameView *>(s->host.minecraft_game);
    if (game && game->level_renderer) {
        const auto *camera = static_cast<const u8 *>(game->level_renderer) + 0x650;
        const float *position = render_camera_culling_position(camera);
        net_log_hex("eye-x", std::bit_cast<u32>(position[0]));
        net_log_hex("eye-y", std::bit_cast<u32>(position[1]));
        net_log_hex("eye-z", std::bit_cast<u32>(position[2]));
        static constexpr const char *queue_names[] = {
            "queue-0", "queue-1", "queue-2", "queue-3", "queue-4", "queue-5", "queue-6",
            "queue-7", "queue-8", "queue-9", "queue-10", "queue-11", "queue-12",
        };
        const auto *view = reinterpret_cast<const ThumbnailCameraView *>(camera);
        for (unsigned i = 0; i < 13; i++) {
            const auto &queue = view->queues[i];
            if (queue.end >= queue.begin && queue.end <= queue.capacity) {
                net_log_dec(queue_names[i], (queue.end - queue.begin) / sizeof(void *));
            }
        }
    }
    net_log_close();
}
