#include "render_timing.h"
#include "terrain_render_timing.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"
#include "../core/network/platform/network_clock.h"
#include "../core/ui/overlays/profiler_overlay.h"

/* all three functions run on the main thread, frame intervals are measured between successive
   RenderFrameAndDispatchClients entries, GPU waits that happen outside a frame body (resource reloads) are
   counted too */

enum {
    TICKS_PER_US = 268,
    REPORT_INTERVAL_TICKS = 2 * 268111856u,
    LINE_CAPACITY = 400,
};

struct RenderCost {
    u32 ticks, calls, max_ticks;
};

constinit static NuMC3DS_Hook frame_hook{}, update_hook{}, wait_hook{};
constinit static RenderCost frame_cost{}, update_cost{}, wait_cost{}, interval_cost{};
constinit static u32 last_frame{}, last_report{};

static void add(RenderCost *cost, u32 ticks) {
    cost->ticks += ticks;
    cost->calls++;
    if (ticks > cost->max_ticks) {
        cost->max_ticks = ticks;
    }
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

/* Average and maximum in tenths of a millisecond */
static void cost_fields(char *line, unsigned *length, const char *name, const RenderCost *cost, u32 frames) {
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-avg-tenth-ms=", frames ? cost->ticks / frames / (TICKS_PER_US * 100) : 0);
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-max-tenth-ms=", cost->max_ticks / (TICKS_PER_US * 100));
}

static void report(u32 now) {
    if (!last_report) {
        last_report = now;
        return;
    }
    u32 elapsed = now - last_report;
    if (elapsed < REPORT_INTERVAL_TICKS) {
        return;
    }
    u32 frames = frame_cost.calls;
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS render-cost frames=");
    append_int(line, sizeof(line), &length, static_cast<int>(frames));
    field(line, &length, " fps-tenth=",
          elapsed ? static_cast<u32>(static_cast<unsigned long long>(frames) * 10 * 268111856u / elapsed) : 0);
    cost_fields(line, &length, "interval", &interval_cost, interval_cost.calls);
    cost_fields(line, &length, "frame", &frame_cost, frames);
    cost_fields(line, &length, "update", &update_cost, frames);
    cost_fields(line, &length, "gpu-wait", &wait_cost, frames);
    field(line, &length, " gpu-wait-calls=", wait_cost.calls);
    unsigned presented_fps, presented_ms;
    if (profiler_overlay_frame_metrics(&presented_fps, &presented_ms)) {
        field(line, &length, " present-fps-tenth=", presented_fps);
        field(line, &length, " present-avg-tenth-ms=", presented_ms);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    terrain_render_timing_report(frames);
    frame_cost = update_cost = wait_cost = interval_cost = (RenderCost){};
    last_report = now;
}

using Forward = void (*)(u32, u32, u32, u32);

static void frame(u32 a, u32 b, u32 c, u32 d) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<Forward>(frame_hook.trampoline)(a, b, c, d);
        return;
    }
    u32 start = network_clock_ticks();
    if (last_frame) {
        add(&interval_cost, start - last_frame);
    }
    last_frame = start;
    reinterpret_cast<Forward>(frame_hook.trampoline)(a, b, c, d);
    u32 end = network_clock_ticks();
    add(&frame_cost, end - start);
    report(end);
}

/* ClientInstance::update(client, paused): paused must reach Minecraft::update */
static void update(u32 a, u32 b, u32 c, u32 d) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<Forward>(update_hook.trampoline)(a, b, c, d);
        return;
    }
    u32 start = network_clock_ticks();
    reinterpret_cast<Forward>(update_hook.trampoline)(a, b, c, d);
    add(&update_cost, network_clock_ticks() - start);
}

static void gpu_wait() {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)()>(wait_hook.trampoline)();
        return;
    }
    u32 start = network_clock_ticks();
    reinterpret_cast<void (*)()>(wait_hook.trampoline)();
    add(&wait_cost, network_clock_ticks() - start);
}

/* unavailable hooks leave their matching diagnostic columns at zero */
int render_timing_install() {
    (void)hook_install_layer_pair(&frame_hook, 0x00230B28u, frame, 0xE92D4FF0u, 0xE1A04000u);
    (void)hook_install_layer_pair(&update_hook, SEAM_ClientInstance_update, update, 0xE92D4010u, 0xE1A04000u);
    (void)hook_install_layer_pair(&wait_hook, SEAM_nngxWaitCmdlistDone, gpu_wait, 0xE92D4070u, 0xE3A05000u);
    return 0;
}
