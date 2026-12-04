#include "ui_screen_vtables.h"
#include "leave_screen_ui.h"

#include "progress_panorama.h"
#include "quit_screen_panorama.h"
#include "progress_tips.h"
#include "seams.h"
#include "state.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"

enum {
    LEAVE_TOP_SCREEN_WIDTH = 400,
};

static constexpr float LEAVE_PROMPT_TEXT_Y = 165.0f;
static constexpr Color text_color = {1.0f, 1.0f, 1.0f, 1.0f};

using ConstructorFn = void *(*)(void *, void *, void *);
using RenderFn = void (*)(void *, int, int, int);
using BackgroundFn = void (*)(void *, int);

constinit static NuMC3DS_Hook constructor_hook{};
constinit static NuMC3DS_Hook render_hook{};
constinit static NuMC3DS_Hook dtor_hook{};

constinit static UiProgressTips tips{};
constinit static int tips_ready{};
constinit static void *leave_screen{};

static void *on_dtor(void *screen) {
    progress_panorama_end(screen);
    if (leave_screen == screen) {
        leave_screen = nullptr;
        progress_tips_reset(&tips);
        tips_ready = 0;
    }
    return (reinterpret_cast<void *(*)(void *)>(dtor_hook.trampoline))(screen);
}

static void *on_construct(void *screen, void *game, void *client) {
    void *result = (reinterpret_cast<ConstructorFn>(constructor_hook.trampoline))(screen, game, client);
    leave_screen = result;
    progress_tips_reset(&tips);
    tips_ready = 0;
    progress_panorama_begin(result);
    return result;
}

static void on_render(void *screen, int touch_x, int touch_y, int use_screen) {
    u32 message = 0;

    if (!ui_resources_ready()) {
        (reinterpret_cast<RenderFn>(render_hook.trampoline))(screen, touch_x, touch_y, use_screen);
        return;
    }

    if (!tips_ready) {
        progress_tips_begin(screen, &tips);
        tips_ready = 1;
    }

    if (use_screen & UI_SCREEN_BOTTOM) {
        BackgroundFn bg_fn =
            (reinterpret_cast<BackgroundFn>((*static_cast<void ***>(screen))[SCREEN_VTBL_RENDER_BACKGROUND]));
        if (bg_fn) {
            bg_fn(screen, use_screen);
        }
        progress_tips_draw(screen, &tips);
        return;
    }

    if (!(use_screen & UI_SCREEN_TOP)) {
        return;
    }

    void *font = ui_screen_font(screen);
    if (!font || !ui_localized_string("menu.LeaveLevel.prompt", "", &message)) {
        return;
    }

    int width = ui_seam_text_width(font, &message, 1.0f);
    (reinterpret_cast<DrawText>(SEAM_DrawText))(font, static_cast<float>((LEAVE_TOP_SCREEN_WIDTH - width) / 2),
                                                LEAVE_PROMPT_TEXT_Y, 1.0f, &message, &text_color, 0, 0u);
    ui_seam_string_destroy(&message);
}

int leave_screen_ui_install_hooks() {
    constructor_hook.target = SEAM_LeaveProgressScreen_ctor;
    constructor_hook.expected[0] = 0xE92D4070u;
    constructor_hook.expected[1] = 0xE24DD008u;
    constructor_hook.replacement = reinterpret_cast<u32>(on_construct);
    if (s->host.install_hook(&constructor_hook)) {
        return -24;
    }

    render_hook.target = SEAM_LeaveProgressScreen_render;
    render_hook.expected[0] = 0xE92D4030u;
    render_hook.expected[1] = 0xE1A04000u;
    render_hook.replacement = reinterpret_cast<u32>(on_render);
    if (s->host.install_hook(&render_hook)) {
        return -25;
    }

    dtor_hook.target = SEAM_LeaveProgressScreen_dtor;
    dtor_hook.expected[0] = 0xE59F2074u;
    dtor_hook.expected[1] = 0xE92D4070u;
    dtor_hook.replacement = reinterpret_cast<u32>(on_dtor);
    if (s->host.install_hook(&dtor_hook)) {
        return -26;
    }

    return quit_screen_panorama_install();
}
