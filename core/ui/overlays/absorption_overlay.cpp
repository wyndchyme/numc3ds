#include "absorption_overlay.h"
#include "hud_quad.h"
#include "bottom_status.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../settings/video_settings.h"

namespace {
constexpr int hearts_per_row = 10;
constexpr int heart_step_x = 16;
constexpr int heart_step_y = 20;
constexpr int background_u = 16;
constexpr int flashing_background_u = 25;
constexpr int full_absorption_offset = 144;
constexpr int half_absorption_offset = 153;
constexpr int full_health_offset = 36;
constexpr int half_health_offset = 45;
constexpr int native_heart_bases[] = {16, 52, 88};

struct HealthComponent {
    void *vtable;
    void *game;
    int x;
    int y;
};
static_assert(offsetof(HealthComponent, x) == 8);
static_assert(offsetof(HealthComponent, y) == 12);

constinit HudQuad *scratch{};
constinit unsigned capacity{};

bool is_background(const HudQuad &quad) {
    return quad.u == background_u || quad.u == flashing_background_u;
}

int absorption_base(const HudQuad &quad) {
    // native normal, poison and wither heart rows use the same relative UV offsets
    for (int base : native_heart_bases) {
        if (quad.u == base + full_absorption_offset || quad.u == base + half_absorption_offset) {
            return base;
        }
    }
    return -1;
}

bool reserve(unsigned needed) {
    if (needed <= capacity) {
        return true;
    }
    if (needed > UINT32_MAX / sizeof(HudQuad)) {
        return false;
    }
    auto *next = static_cast<HudQuad *>(s->host.heap_alloc(needed * sizeof(HudQuad)));
    if (!next) {
        return false;
    }
    if (scratch) {
        s->host.heap_free(scratch);
    }
    scratch = next;
    capacity = needed;
    return true;
}

void place_overlay(HudQuad &quad, int target, unsigned backgrounds, const HudQuadVector &source,
                   const HealthComponent &component) {
    int slot = static_cast<int>(backgrounds) - 1;
    for (const HudQuad *original = source.begin; original != source.end; original++) {
        if (is_background(*original) && slot-- == target) {
            quad.x = original->x;
            quad.y = original->y;
            return;
        }
    }
    quad.x = component.x + target % hearts_per_row * heart_step_x;
    quad.y = component.y + target / hearts_per_row * heart_step_y;
}

void draw_health(void *object, void *texture, const HudQuadVector *source) {
    auto original_draw = bottom_status_draw;
    if (video_settings_get(VIDEO_HUD_LOCATION) != VIDEO_HUD_BOTTOM || !source->begin || source->begin == source->end) {
        original_draw(object, texture, source);
        return;
    }
    unsigned gold = 0;
    unsigned backgrounds = 0;
    for (const HudQuad *quad = source->begin; quad != source->end; quad++) {
        gold += absorption_base(*quad) >= 0;
        backgrounds += is_background(*quad);
    }
    const unsigned count = static_cast<unsigned>(source->end - source->begin);
    if (!gold || gold > (UINT32_MAX - count) / 2 || !reserve(count + 2 * gold)) {
        original_draw(object, texture, source);
        return;
    }
    const auto &component = *static_cast<const HealthComponent *>(object);
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(component.game);
    if (!player) {
        original_draw(object, texture, source);
        return;
    }
    const int max_health = reinterpret_cast<int (*)(void *)>(SEAM_Mob_getMaxHealth)(player);
    const int health = reinterpret_cast<int (*)(void *)>(SEAM_Mob_getHealth)(player);
    const int health_slots = max_health > 0 ? max_health / 2 + max_health % 2 : 0;
    if (!health_slots) {
        original_draw(object, texture, source);
        return;
    }
    unsigned used = 0;
    int slot = static_cast<int>(backgrounds);
    for (const HudQuad *quad = source->begin; quad != source->end; quad++) {
        if (is_background(*quad)) {
            --slot;
        }
        if (slot >= health_slots) {
            continue;
        }
        int base = absorption_base(*quad);
        if (base < 0) {
            scratch[used++] = *quad;
        } else if (slot * 2 < health) {
            HudQuad red = *quad;
            red.u = base + (slot * 2 + 1 < health ? full_health_offset : half_health_offset);
            scratch[used++] = red;
        }
    }
    int target = static_cast<int>(gold);
    for (const HudQuad *quad = source->begin; quad != source->end; quad++) {
        if (absorption_base(*quad) < 0) {
            continue;
        }
        HudQuad overlay = *quad;
        place_overlay(overlay, --target, backgrounds, *source, component);
        if (target >= health_slots) {
            HudQuad background = overlay;
            background.u = background_u;
            scratch[used++] = background;
        }
        scratch[used++] = overlay;
    }
    HudQuadVector result{scratch, scratch + used, scratch + capacity};
    original_draw(object, texture, &result);
}
}  // namespace

void absorption_overlay_reset() {
    if (scratch) {
        s->host.heap_free(scratch);
    }
    scratch = nullptr;
    capacity = 0;
}

int absorption_overlay_install() {
    return hook_manager_patch_call(SEAM_HudHealth_drawQuadsCall, 0xebf05ca4u, reinterpret_cast<u32>(draw_health));
}
