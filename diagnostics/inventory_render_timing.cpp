#include "inventory_render_timing.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/network/platform/network_clock.h"

enum { TICKS_PER_US = 268, REPORT_TICKS = 2 * 268111856u };

struct InventoryRenderCost {
    u32 passes, total, native, icons, icon_calls, maximum, top, bottom;
};

using RenderIcon = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, const void *, int, int, float, float, float, float,
                                                             float);

constinit static NuMC3DS_Hook icon_hook{};
constinit static InventoryRenderCost cost{};
constinit static unsigned active{};
constinit static u32 last_report{};

u32 inventory_render_timing_begin() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    u32 now = network_clock_ticks();
    if (!last_report || now - last_report > 2u * REPORT_TICKS) {
        cost = (InventoryRenderCost){};
        last_report = now;
    }
    active++;
    return now ? now : 1;
}

u32 inventory_render_timing_mark(u32 started) {
    return started && sd_logger_enabled() ? network_clock_ticks() : 0;
}

void inventory_render_timing_native_done(u32 started) {
    if (started && sd_logger_enabled()) {
        cost.native += network_clock_ticks() - started;
    }
}

static void field(char *line, unsigned capacity, unsigned *length, const char *name, u32 value) {
    append(line, capacity, length, name);
    append_int(line, capacity, length, static_cast<int>(value));
}

void inventory_render_timing_end(u32 started, unsigned mask) {
    if (!started) {
        return;
    }
    active--;
    if (!sd_logger_enabled()) {
        return;
    }
    u32 now = network_clock_ticks();
    u32 elapsed = now - started;
    cost.passes++;
    cost.total += elapsed;
    cost.top += (mask & 0x40u) != 0;
    cost.bottom += (mask & 0x80u) != 0;
    if (elapsed > cost.maximum) {
        cost.maximum = elapsed;
    }
    if (active || now - last_report < REPORT_TICKS) {
        return;
    }
    char line[256] = {};
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS inventory-cost");
    field(line, sizeof(line), &length, " passes=", cost.passes);
    field(line, sizeof(line), &length, " total-us=", cost.total / TICKS_PER_US);
    field(line, sizeof(line), &length, " native-us=", cost.native / TICKS_PER_US);
    field(line, sizeof(line), &length, " icons-us=", cost.icons / TICKS_PER_US);
    field(line, sizeof(line), &length, " icons=", cost.icon_calls);
    field(line, sizeof(line), &length, " max-us=", cost.maximum / TICKS_PER_US);
    field(line, sizeof(line), &length, " top=", cost.top);
    field(line, sizeof(line), &length, " bottom=", cost.bottom);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    cost = (InventoryRenderCost){};
    last_report = now;
}

[[gnu::pcs("aapcs-vfp")]] static void render_icon(void *renderer, const void *item, int context, int glint,
                                                          float x, float y, float alpha, float brightness,
                                                          float scale) {
    if (!active || !sd_logger_enabled()) {
        reinterpret_cast<RenderIcon>(icon_hook.trampoline)(renderer, item, context, glint, x, y, alpha, brightness,
                                                           scale);
        return;
    }
    u32 started = network_clock_ticks();
    reinterpret_cast<RenderIcon>(icon_hook.trampoline)(renderer, item, context, glint, x, y, alpha, brightness, scale);
    cost.icons += network_clock_ticks() - started;
    cost.icon_calls++;
}

int inventory_render_timing_install() {
    return hook_install_layer_pair(&icon_hook, SEAM_ItemRenderer_renderGuiItemNew, render_icon, 0xE92D43F0u,
                                   0xE1A06003u);
}
