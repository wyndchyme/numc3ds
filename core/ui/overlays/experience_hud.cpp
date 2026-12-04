#include "experience_hud.h"
#include "hud_quad.h"
#include "absorption_overlay.h"
#include "bottom_status.h"
#include "hand_visibility.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../render/map/map_transform.h"
#include "../../settings/video_settings.h"
#include "../framework/ui_runtime.h"

namespace {
constexpr int original_bar_width = 364;
constexpr int bottom_bar_x = 8;
constexpr int bottom_bar_y = 44;
constexpr int bottom_bar_width = 304;
constexpr float bottom_level_scale = 1.0f;
constexpr float bottom_level_y = 42.5f;
constexpr int bottom_status_y = 41;
constexpr Color experience_color{0.5f, 1.0f, 0.125f, 1.0f};

struct ExperienceComponent {
    void *vtable;
    void *game;
    int x;
    int y;
    u32 reserved10;
    HudQuadVector quads;
    float fraction;
};

struct HudExperienceView {
    u8 reserved00[0x90];
    void *health;
    void *armor;
    void *food;
    void *air;
    ExperienceComponent *experience;
};

static_assert(sizeof(HudQuad) == 0x20);
static_assert(offsetof(ExperienceComponent, quads) == 0x14);
static_assert(offsetof(ExperienceComponent, fraction) == 0x20);
static_assert(sizeof(ExperienceComponent) == 0x24);
static_assert(offsetof(HudExperienceView, health) == 0x90);
static_assert(offsetof(HudExperienceView, food) == 0x98);
static_assert(offsetof(HudExperienceView, experience) == 0xA0);

using ComponentRender = void (*)(void *);
using RenderBottom = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, int, int, float);

constinit NuMC3DS_Hook bottom_hook{};
constinit NuMC3DS_Hook destroy_hook{};
constinit UiCachedText level_text{};
constinit void *level_owner{};

bool bottom_enabled() {
    return video_settings_get(VIDEO_HUD_LOCATION) == VIDEO_HUD_BOTTOM;
}

void render_component(void *component) {
    reinterpret_cast<ComponentRender>((*static_cast<void ***>(component))[3])(component);
}

void render_top_status(void *component) {
    if (!bottom_enabled()) {
        render_component(component);
    }
}

void render_bottom_experience(void *screen) {
    auto *hud = static_cast<HudExperienceView *>(screen);
    auto *component = hud->experience;
    auto *game = static_cast<MinecraftGameView *>(ui_screen_game(screen));
    void *player = game ? reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game) : nullptr;
    if (!component || !player ||
        reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[0x278 / sizeof(void *)])(player)) {
        return;
    }
    const auto &original = component->quads;
    if (!original.begin || original.end - original.begin != 2) {
        return;
    }
    HudQuad quads[2];
    const int original_x = component->x - original_bar_width / 2;
    for (unsigned i = 0; i < 2; ++i) {
        quads[i] = original.begin[i];
        quads[i].x -= original_x;
        quads[i].y -= component->y;
    }
    HudQuadVector vector{quads, quads + 2, quads + 2};
    void *gui = game->inventory_selection;
    reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor)(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
    MapTransform bar_transform;
    map_transform_push(&bar_transform);
    map_transform_translate(&bar_transform, bottom_bar_x, bottom_bar_y, 0.f);
    map_transform_scale(&bar_transform, static_cast<float>(bottom_bar_width) / original_bar_width);
    reinterpret_cast<void (*)(void *, void *, const HudQuadVector *)>(SEAM_HudComponent_drawQuads)(
        component, static_cast<u8 *>(gui) + SEAM_GuiData_iconsTextureOffset, &vector);
    map_transform_pop(&bar_transform);
    bottom_status_render(hud->health, bottom_bar_x, bottom_status_y, false);
    bottom_status_render(hud->food, bottom_bar_x + bottom_bar_width, bottom_status_y, true);
    const int level = reinterpret_cast<int (*)(void *)>(SEAM_Player_getExperienceLevel)(player);
    if (level > 0) {
        char text[16]{};
        unsigned length = 0;
        append_int(text, sizeof(text), &length, level);
        if (level_owner != screen) {
            ui_cached_text_reset(&level_text);
            level_owner = screen;
        }
        ui_cached_text_set(screen, &level_text, text);
        const float width = static_cast<float>(level_text.width) * bottom_level_scale;
        ui_cached_text_draw_scaled(screen, &level_text, (320.0f - width) / 2, bottom_level_y, 1, bottom_level_scale,
                                   &experience_color);
    }
}

[[gnu::pcs("aapcs-vfp")]] void render_bottom(void *screen, int x, int y, float tick) {
    reinterpret_cast<RenderBottom>(bottom_hook.trampoline)(screen, x, y, tick);
    if (bottom_enabled() && ui_ingame_hud_ready(screen) && !top_hud_visibility_hidden()) {
        render_bottom_experience(screen);
    }
}

void *destroy(void *screen) {
    absorption_overlay_reset();
    if (level_owner == screen) {
        ui_cached_text_reset(&level_text);
        level_owner = nullptr;
    }
    return reinterpret_cast<void *(*)(void *)>(destroy_hook.trampoline)(screen);
}
}  // namespace

int experience_hud_install() {
    int result = absorption_overlay_install();
    if (!result) {
        result = bottom_status_install();
    }
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_HudScreen_renderHealthCall, 0xE12FFF31u, reinterpret_cast<u32>(render_top_status));
    if (!result) {
        result = hook_manager_patch_call(SEAM_HudScreen_renderFoodCall, 0xE12FFF31u,
                                         reinterpret_cast<u32>(render_top_status));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_HudScreen_renderExperienceCall, 0xE12FFF31u,
                                         reinterpret_cast<u32>(render_top_status));
    }
    if (!result) {
        result = hook_install_layer_pair(&bottom_hook, SEAM_InGamePlayScreen_renderBottomScreen, render_bottom,
                                         0xE92D4FF0u, 0xE1A05000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&destroy_hook, SEAM_HudScreen_destructor, destroy, 0xE59F23D4u, 0xE92D41F0u);
    }
    return result;
}
