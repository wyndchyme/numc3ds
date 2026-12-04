#include "title_service.h"
#include "ui_runtime.h"
#include "ui_widgets.h"
#include "internal.h"
#include "ui/text/ui_text_format.h"

enum { TICK_MILLISECONDS = 50, ACTIONBAR_MILLISECONDS = 3000, TITLE_TEXT_CAPACITY = 152 };

static constexpr float TITLE_SCALE = 2.0f;
static constexpr float SUBTITLE_SCALE = 1.5f;

struct TitleHudState {
    UiCachedText title_cache;
    UiCachedText subtitle_cache;
    UiCachedText actionbar_cache;
    char title[TITLE_TEXT_CAPACITY];
    char subtitle[TITLE_TEXT_CAPACITY];
    char actionbar[TITLE_TEXT_CAPACITY];
    u32 title_started;
    u32 actionbar_started;
    u32 fade_in_ms;
    u32 stay_ms;
    u32 fade_out_ms;
    u8 title_active;
    u8 actionbar_active;
};

static TitleHudState title_hud = {.title_cache = {},
                                  .subtitle_cache = {},
                                  .actionbar_cache = {},
                                  .title = {},
                                  .subtitle = {},
                                  .actionbar = {},
                                  .title_started = {},
                                  .actionbar_started = {},
                                  .fade_in_ms = 500,
                                  .stay_ms = 3500,
                                  .fade_out_ms = 1000,
                                  .title_active = {},
                                  .actionbar_active = {}};

static u32 ticks_to_ms(int ticks) {
    if (ticks <= 0) {
        return 0;
    }
    if (static_cast<u32>(ticks) > 0xFFFFFFFFu / TICK_MILLISECONDS) {
        return 0xFFFFFFFFu;
    }
    return static_cast<u32>(ticks) * TICK_MILLISECONDS;
}

void title_service_handle_packet(int action, const char *text, int fade_in, int stay, int fade_out) {
    switch (action) {
        case TITLE_ACTION_CLEAR: /* clear preserves animation times and actionbar */
            title_hud.title[0] = title_hud.subtitle[0] = 0;
            title_hud.title_active = 0;
            break;
        case TITLE_ACTION_RESET:
            title_service_reset();
            break;
        case TITLE_ACTION_TITLE:
            ui_text_format_copy(title_hud.title, sizeof(title_hud.title), text);
            title_hud.title_started = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
            title_hud.title_active = title_hud.title[0] != 0;
            break;
        case TITLE_ACTION_SUBTITLE: /* Subtitle can be set before or after the title */
            ui_text_format_copy(title_hud.subtitle, sizeof(title_hud.subtitle), text);
            break;
        case TITLE_ACTION_ACTIONBAR:
            ui_text_format_copy(title_hud.actionbar, sizeof(title_hud.actionbar), text);
            title_hud.actionbar_started = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
            title_hud.actionbar_active = title_hud.actionbar[0] != 0;
            break;
        case TITLE_ACTION_TIMES:
            if (fade_in >= 0) {
                title_hud.fade_in_ms = ticks_to_ms(fade_in);
            }
            if (stay >= 0) {
                title_hud.stay_ms = ticks_to_ms(stay);
            }
            if (fade_out >= 0) {
                title_hud.fade_out_ms = ticks_to_ms(fade_out);
            }
            break;
    }
}

static float title_alpha(u32 elapsed) {
    if (elapsed < title_hud.fade_in_ms) {
        return title_hud.fade_in_ms ? static_cast<float>(elapsed) / static_cast<float>(title_hud.fade_in_ms) : 1.0f;
    }
    u32 phase = elapsed - title_hud.fade_in_ms;
    if (phase < title_hud.stay_ms) {
        return 1.0f;
    }
    phase -= title_hud.stay_ms;
    if (phase < title_hud.fade_out_ms) {
        return title_hud.fade_out_ms ? 1.0f - static_cast<float>(phase) / static_cast<float>(title_hud.fade_out_ms)
                                     : 0.0f;
    }
    title_hud.title_active = 0;
    return 0.0f;
}

static float exp2_fraction(float value) {
    union {
        u32 bits;
        float value;
    } scale;
    int whole = static_cast<int>(value);
    if (value < static_cast<float>(whole)) {
        whole--;
    }
    float part = value - static_cast<float>(whole);
    float polynomial =
        1.0f +
        part * (0.69314718f + part * (0.24022651f + part * (0.05550411f + part * (0.00961813f + part * 0.00133336f))));
    scale.bits = static_cast<u32>(127 + whole) << 23;
    return polynomial * scale.value;
}

static float actionbar_alpha(u32 elapsed) {
    if (elapsed >= ACTIONBAR_MILLISECONDS) {
        title_hud.actionbar_active = 0;
        return 0.0f;
    }
    if (!elapsed) {
        return 1.0f;
    }
    float progress = static_cast<float>(elapsed) / static_cast<float>(ACTIONBAR_MILLISECONDS);
    return 1.0f - exp2_fraction(10.0f * (progress - 1.0f));
}

static void draw_faded_shadow(void *screen, UiCachedText *cache, float x, float y, float scale, float alpha) {
    Color text = {1.0f, 1.0f, 1.0f, alpha};
    ui_cached_text_draw_scaled(screen, cache, x, y, 1.0f, scale, &text);
}

void title_service_render(void *screen) {
    float alpha;
    u32 now = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    if (title_hud.title_active) {
        alpha = title_alpha(now - title_hud.title_started);
        if (title_hud.title_active && alpha > 0.0f) {
            ui_cached_text_set(screen, &title_hud.title_cache, title_hud.title);
            ui_cached_text_set(screen, &title_hud.subtitle_cache, title_hud.subtitle);
            if (title_hud.title[0]) {
                draw_faded_shadow(screen, &title_hud.title_cache,
                                  (400.0f - static_cast<float>(ui_cached_text_width_scaled(
                                                screen, &title_hud.title_cache, TITLE_SCALE))) *
                                      0.5f,
                                  title_hud.subtitle[0] ? 102.0f : 111.0f, TITLE_SCALE, alpha);
            }
            if (title_hud.subtitle[0]) {
                draw_faded_shadow(screen, &title_hud.subtitle_cache,
                                  (400.0f - static_cast<float>(ui_cached_text_width_scaled(
                                                screen, &title_hud.subtitle_cache, SUBTITLE_SCALE))) *
                                      0.5f,
                                  title_hud.title[0] ? 124.0f : 113.0f, SUBTITLE_SCALE, alpha);
            }
        }
    }
    if (title_hud.actionbar_active) {
        alpha = actionbar_alpha(now - title_hud.actionbar_started);
        if (title_hud.actionbar_active && alpha > 0.0f) {
            ui_cached_text_set(screen, &title_hud.actionbar_cache, title_hud.actionbar);
            draw_faded_shadow(screen, &title_hud.actionbar_cache,
                              (400.0f - static_cast<float>(title_hud.actionbar_cache.width)) * 0.5f, 167.0f, 1.0f,
                              alpha);
        }
    }
}

void title_service_reset() {
    ui_cached_text_reset(&title_hud.title_cache);
    ui_cached_text_reset(&title_hud.subtitle_cache);
    ui_cached_text_reset(&title_hud.actionbar_cache);
    title_hud.title[0] = 0;
    title_hud.subtitle[0] = 0;
    title_hud.actionbar[0] = 0;
    title_hud.title_started = 0;
    title_hud.actionbar_started = 0;
    title_hud.fade_in_ms = 500;
    title_hud.stay_ms = 3500;
    title_hud.fade_out_ms = 1000;
    title_hud.title_active = 0;
    title_hud.actionbar_active = 0;
}
