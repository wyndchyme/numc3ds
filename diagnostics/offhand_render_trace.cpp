#include "offhand_render_trace.h"
#include "network_debug.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/render/offhand_pose.h"
#include "../core/seams.h"

namespace {
constinit unsigned reports{};
constinit unsigned same_item_frames{};
constinit u32 last_item{};

void render(void *renderer, const void *call, int glint) {
    if (sd_logger_enabled() && reports < 16) {
        const auto *view = static_cast<const HeldItemRenderCallView *>(call);
        u32 item = view->item_id;
        if (item != last_item) {
            last_item = item;
            same_item_frames = 0;
        }
        if (same_item_frames < 2 && net_log_open(NET_LOG_INFO, "offhand", "draw")) {
            const auto *pose = reinterpret_cast<const u32 *>(static_cast<const u8 *>(renderer) + 0x110);
            net_log_dec("item", item);
            net_log_flag("sprite", view->sprite);
            net_log_bytes("scale_f32", &view->scale, sizeof(view->scale));
            net_log_bytes("pose_f32", pose, 16 * sizeof(*pose));
            net_log_close();
            reports++;
            same_item_frames++;
        }
    }
    reinterpret_cast<void (*)(void *, const void *, int)>(SEAM_ItemInHandRenderer_renderCachedMesh)(renderer, call,
                                                                                                    glint);
}
}  // namespace

int offhand_render_trace_install() {
    return hook_manager_patch_call(SEAM_ItemInHandRenderer_offhandDrawCall, 0xebfffe66u, reinterpret_cast<u32>(render));
}
