#include "item/map_saved_data_view.h"
#include "../../seams.h"
#include "map_update_batch.h"
#include "map_renderer.h"
#include "../../state.h"
#include "../../../diagnostics/network_performance.h"
#include "../../network/platform/network_clock.h"
#include "../../ui/overlays/map_preview_texture.h"
#include "../../item/map_upload_guard.h"
#include "../../../diagnostics/frame_timing.h"

constinit static NuMC3DS_Hook sample_hook{};
constinit static void *active_data{};
constinit static int active_changed{};

void map_update_batch_notify(void *data) {
    if (!data || !static_cast<MapSavedDataView *>(data)->pixels) {
        return;
    }
    if (data == active_data) {
        active_changed = 1;
        return;
    }
    map_preview_texture_dirty(data);
    map_upload_guard_dirty(data);
    map_renderer_update(data);
}

static void on_sample(void *item, void *level, void *entity, void *data) {
    u32 started = network_performance_begin();
    void *previous_data = active_data;
    int previous_changed = active_changed;
    active_data = data;
    active_changed = 0;
    frame_timing_map_sample(item, level, entity, data, reinterpret_cast<MapSampleFunction>(sample_hook.trampoline));
    int changed = active_changed;
    active_data = previous_data;
    active_changed = previous_changed;
    if (changed) {
        map_update_batch_notify(data);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, network_performance_record(NET_PERF_MAP, started, 0));
}

int map_update_batch_install() {
    sample_hook.target = SEAM_MapItem_updateMapData;
    sample_hook.expected[0] = 0xE92D4FFFu;
    sample_hook.expected[1] = 0xE1A05002u;
    sample_hook.replacement = reinterpret_cast<u32>(on_sample);
    return s->host.install_hook(&sample_hook);
}
