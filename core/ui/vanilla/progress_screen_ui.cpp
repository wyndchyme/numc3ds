#include "ui_screen_vtables.h"

#include "../../../diagnostics/messages.h"
#include "progress_screen_ui.h"
#include "progress_panorama.h"
#include "patch_notes_update_progress.h"
#include "../../update/update_service.h"
#include "audio/loading_music.h"
#include "resourcepack/resource_pack_panorama.h"
#include "resourcepack/server_pack_session.h"
#include "ui_localize.h"

#include "leave_screen_ui.h"
#include "progress_tips.h"
#include "xp_progress_bar.h"
#include "seams.h"
#include "state.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"
#include "ui_widgets.h"
#include "world_transfer/world_transfer_service.h"
#include "world/make_infinite_progress.h"
#include "../../../diagnostics/loading_timing.h"

enum {
    PROGRESS_HANDLER_VTBL_STATUS = 6,
};

constinit static NuMC3DS_Hook state_progress_setup{};
constinit static NuMC3DS_Hook state_progress_render{};
constinit static NuMC3DS_Hook state_progress_dtor{};
constinit static NuMC3DS_Hook state_panorama_render{};
constinit static u32 state_progress_empty_splash{};
constinit static u8 state_progress_empty_splash_ready{};

constinit static void *state_progress_screen{};

void *progress_screen_ui_current_screen() {
    return state_progress_screen;
}

constinit static UiXpProgressBar state_progress_bar{};
constinit static UiProgressTips state_progress_tips{};

enum {
    PROGRESS_TOP_SCREEN_WIDTH = 400,
    PROGRESS_PHASE_TEXT_Y = 165,
    PROGRESS_WIDGET_PERCENT_OFFSET = 0x5C,
    PROGRESS_HANDLER_GET_MESSAGE_VTABLE_INDEX = 8,
    PANORAMA_SPLASH_BEGIN_OFFSET = 0x120,
    PANORAMA_SPLASH_END_OFFSET = 0x124,
    PANORAMA_SPLASH_INDEX_OFFSET = 0x12C
};

static constexpr Color loading_text_color = {1.0f, 1.0f, 1.0f, 1.0f};

using ProgressSetupFn = void (*)(void *);
using ProgressMessageFn = void (*)(u32 *, void *);
using ProgressBackgroundFn = void (*)(void *, int);
using ScreenRenderFn = void (*)(void *, int, int, int);
using ProgressClientReadyFn = int (*)(void *);
using ProgressDtorFn = void *(*)(void *);
using PanoramaRenderFn = void (*)(void *, void *);

static int install(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, int code) {
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    return s->host.install_hook(hook) ? code : 0;
}

static int string_empty(const u32 *value) {
    const char *text = nullptr;
    if (value) {
        cp(&text, value, sizeof(text));
    }
    return !text || !*text;
}

static int progress_client_ready(UiProgressScreenView *view) {
    return view && view->progress_handler && ui_screen_game(view) &&
           (reinterpret_cast<ProgressClientReadyFn>(SEAM_ProgressScreen_clientReady))(ui_screen_game(view)) &&
           view->timer <= 0.0f && view->countdown <= 0;
}

static float progress_percent(UiProgressScreenView *view) {
    float value = 0.0f;
    if (view && view->top_progress_widget) {
        value =
            *reinterpret_cast<float *>(static_cast<u8 *>(view->top_progress_widget) + PROGRESS_WIDGET_PERCENT_OFFSET);
    }
    if (value < 0.0f) {
        value = 0.0f;
    }
    if (value > 100.0f) {
        value = 100.0f;
    }
    return value;
}

static void on_progress_setup(void *screen) {
    const void *handler = static_cast<UiProgressScreenView *>(screen)->progress_handler;
    const bool updater = patch_notes_update_progress_matches(handler);
    const bool loading_world = !updater && !make_infinite_progress_matches(handler) && !world_transfer_is_active();
    if (loading_world) {
        loading_timing_begin();
        loading_music_begin(screen, ui_screen_game(screen));
        resource_pack_panorama_begin_loading();
        if (s) {
            diagnostic_message(DIAGNOSTIC_WORLD_LOADING_STARTED);
        }
    }
    if (!ui_resources_ready()) {
        state_progress_screen = screen;
        (reinterpret_cast<ProgressSetupFn>(state_progress_setup.trampoline))(screen);
        progress_panorama_begin(screen);
        return;
    }
    if (state_progress_screen && state_progress_screen != screen) {
        xp_progress_bar_reset(&state_progress_bar);
        progress_tips_reset(&state_progress_tips);
    }
    (reinterpret_cast<ProgressSetupFn>(state_progress_setup.trampoline))(screen);
    state_progress_screen = screen;
    progress_panorama_begin(screen);
    if (!updater || patch_notes_update_progress_has_bar(handler)) {
        xp_progress_bar_build(screen, &state_progress_bar);
    }
    progress_tips_begin(screen, &state_progress_tips);
}

static void on_progress_render(void *screen, int touch_x, int touch_y, int use_screen) {
    UiProgressScreenView *view = static_cast<UiProgressScreenView *>(screen);
    void *handler = view->progress_handler;
    const bool updater = patch_notes_update_progress_matches(handler);
    const bool show_bar = !updater || patch_notes_update_progress_has_bar(handler);
    if (!updater && (use_screen & UI_SCREEN_TOP)) {
        loading_timing_sample(screen);
        if (server_pack_session_tick(screen)) {
            return;
        }
    }
    int conversion = make_infinite_progress_matches(handler);
    void *font = ui_screen_font(screen);
    u32 phase = 0;
    const u32 *message = &view->localized_label;
    const char *pack_message_key = updater ? nullptr : server_pack_session_loading_key();
    int phase_ready = 0;

    if (!ui_resources_ready()) {
        (reinterpret_cast<ScreenRenderFn>(state_progress_render.trampoline))(screen, touch_x, touch_y, use_screen);
        return;
    }

    if (!updater) {
        world_transfer_tick(screen);
    }
    if (use_screen & UI_SCREEN_BOTTOM) {
        ProgressBackgroundFn bg_fn =
            (reinterpret_cast<ProgressBackgroundFn>((*static_cast<void ***>(screen))[SCREEN_VTBL_RENDER_BACKGROUND]));
        if (bg_fn) {
            bg_fn(screen, use_screen);
        }
        progress_tips_draw(screen, &state_progress_tips);
        return;
    }

    if (!(use_screen & UI_SCREEN_TOP)) {
        return;
    }

    const bool transfer = !updater && world_transfer_is_active();

    if (transfer) {
        const char *transfer_message = world_transfer_progress_message();
        if (transfer_message && transfer_message[0]) {
            ui_seam_string_init(&phase, transfer_message);
            message = &phase;
            phase_ready = 1;
        }
    } else if (updater) {
        if (patch_notes_update_progress_message(handler, &phase)) {
            message = &phase;
            phase_ready = 1;
        }
    } else if (pack_message_key) {
        if (ui_localized_string(pack_message_key, nullptr, &phase)) {
            message = &phase;
            phase_ready = 1;
        }
    } else if (!updater && (conversion || progress_client_ready(view))) {
        ProgressMessageFn message_fn = reinterpret_cast<ProgressMessageFn>(
            (*static_cast<void ***>(handler))[PROGRESS_HANDLER_GET_MESSAGE_VTABLE_INDEX]);
        if (message_fn) {
            message_fn(&phase, handler);
            if (!string_empty(&phase)) {
                message = &phase;
                phase_ready = 1;
            }
        }
    }

    if (font && !string_empty(message)) {
        int width = ui_seam_text_width(font, message, 1.0f);
        float x = static_cast<float>((PROGRESS_TOP_SCREEN_WIDTH - width) / 2);
        float y = static_cast<float>(PROGRESS_PHASE_TEXT_Y);
        (reinterpret_cast<DrawText>(SEAM_DrawText))(font, x, y, 1.0f, message, &loading_text_color, 0, 0u);
    }

    if (show_bar) {
        float percent;
        if (updater) {
            percent = static_cast<float>(update_progress());
        } else if (transfer) {
            percent = world_transfer_progress_percent();
        } else if (conversion) {
            percent = make_infinite_progress_percent(handler);
        } else if (pack_message_key) {
            percent = server_pack_session_loading_percent();
        } else {
            percent = progress_percent(view);
        }
        if (!state_progress_bar.ready) {
            xp_progress_bar_build(screen, &state_progress_bar);
        }
        xp_progress_bar_draw(screen, &state_progress_bar, percent, touch_x, touch_y);
    }

    if (phase_ready) {
        ui_seam_string_destroy(&phase);
    }
}

/* Hide cubemap splash text during loading and leaving screen draws */
static void on_panorama_render(void *screen, void *context) {
    u32 *selected = nullptr;
    u32 saved = 0;

    if (!ui_resources_ready()) {
        return;
    }

    if (!resource_pack_panorama_refresh(screen, progress_panorama_is_top(context))) {
        return;
    }

    if (progress_panorama_active()) {
        if (!state_progress_empty_splash_ready) {
            ui_seam_string_init(&state_progress_empty_splash, "");
            state_progress_empty_splash_ready = 1;
        }
        u32 *begin = *reinterpret_cast<u32 **>(static_cast<u8 *>(screen) + PANORAMA_SPLASH_BEGIN_OFFSET);
        u32 *end = *reinterpret_cast<u32 **>(static_cast<u8 *>(screen) + PANORAMA_SPLASH_END_OFFSET);
        int index = *reinterpret_cast<int *>(static_cast<u8 *>(screen) + PANORAMA_SPLASH_INDEX_OFFSET);

        if (begin && end && index >= 0 && begin + index < end) {
            selected = begin + index;
            saved = *selected;
            *selected = state_progress_empty_splash;
        }
    }

    (reinterpret_cast<PanoramaRenderFn>(state_panorama_render.trampoline))(screen, context);

    if (selected) {
        *selected = saved;
    }
}

static void *on_progress_dtor(void *screen) {
    void *owner = screen;
    UiProgressScreenView *view = static_cast<UiProgressScreenView *>(screen);
    const bool updater = patch_notes_update_progress_matches(view->progress_handler);
    int conversion = make_infinite_progress_matches(view->progress_handler);
    int entered_world = !updater && !conversion && progress_client_ready(view);
    int reopen = !updater && world_transfer_on_progress_destroy(screen);
    if (entered_world) {
        /* ProgressScreen tick enters gameplay only for completed status 0x10
           read it before the native destructor releases the handler */
        entered_world = (reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(
                            view->progress_handler))[PROGRESS_HANDLER_VTBL_STATUS]))(view->progress_handler) == 0x10;
    }
    if (!updater && !conversion && !entered_world && !world_transfer_is_active()) {
        server_pack_session_reset();
    }
    if (!updater && !conversion && !world_transfer_is_active() && s) {
        diagnostic_message(DIAGNOSTIC_WORLD_LOADING_FINISHED);
    }
    if (state_progress_screen == screen) {
        progress_panorama_end(screen);
        xp_progress_bar_reset(&state_progress_bar);
        progress_tips_reset(&state_progress_tips);
        state_progress_screen = nullptr;
    }
    screen = (reinterpret_cast<ProgressDtorFn>(state_progress_dtor.trampoline))(screen);
    if (!updater && !conversion) {
        loading_music_finish(owner, entered_world);
    }
    if (reopen) {
        world_transfer_reopen_after_progress();
    }
    return screen;
}

int progress_screen_ui_install_hooks() {
    int result = install(&state_progress_setup, SEAM_ProgressScreen_setup, reinterpret_cast<u32>(on_progress_setup),
                         0xE92D4FF0u, 0xE1A04000u, -16);
    if (result) {
        return result;
    }

    result = install(&state_progress_render, SEAM_ProgressScreen_render, reinterpret_cast<u32>(on_progress_render),
                     0xE92D4FFFu, 0xE1A01003u, -17);
    if (result) {
        return result;
    }

    result = install(&state_panorama_render, SEAM_CubemapBackgroundScreen_render,
                     reinterpret_cast<u32>(on_panorama_render), 0xE92D41F0u, 0xE1A05000u, -18);
    if (result) {
        return result;
    }

    result = install(&state_progress_dtor, SEAM_ProgressScreen_dtor, reinterpret_cast<u32>(on_progress_dtor),
                     0xE92D41F0u, 0xE1A05000u, -19);
    if (result) {
        return result;
    }

    result = loading_music_install_hook();
    if (result) {
        return result;
    }
    return leave_screen_ui_install_hooks();
}

void progress_screen_ui_invalidate_resources() {
    progress_panorama_invalidate();
    xp_progress_bar_reset(&state_progress_bar);
    progress_tips_reset(&state_progress_tips);
}
