#include "keyboard_ui.h"
#include "../../../seams.h"
#include <cstddef>
#include "sign_screen.h"
#include "sign_preview.h"
#include "sign_editor_text.h"
#include "hook_manager.h"
#include "state.h"
#include "ui_types.h"
#include "ui_widgets.h"
#include "ui_screen_vtables.h"
#include "../keyboard/keyboard_ui.h"
#include "world/sign/sign_edit_session.h"

struct SignScreenView {
    u8 screen[0x94];
    u32 position[3];
    unsigned ticks;
    int line;
    u32 reserved_a8;
    UiShared close_button;
    void *sign;
    void *reserved_b8;
    int cursor;
    u8 system_keyboard, invalid;
    u8 reserved_c2[2];
};

static_assert(offsetof(SignScreenView, line) == 0xA4, "sign_screen_line_offset");
static_assert(offsetof(SignScreenView, sign) == 0xB4, "sign_screen_sign_offset");
static_assert(sizeof(SignScreenView) == 0xC4, "sign_screen_size");

using SetupFn = void (*)(void *);
constinit static NuMC3DS_Hook setup_hook{}, render_hook{}, tick_hook{}, dtor_hook{};
constinit static SignScreenView *owner{};
constinit static SignEditSession session{};
constinit static SignEditorText editor{};
constinit static int keyboard_opened{}, finished{}, closing{};

static void update_text() {
    if (!sign_editor_text_update(&editor, &session, ui_screen_font(owner), ui_keyboard_state().text,
                                 ui_keyboard_state().cursor)) {
        ui_keyboard_set_text(editor.accepted);
        ui_keyboard_set_cursor(editor.cursor);
    }
    owner->line = editor.line;
}

static void keyboard_action(void *, int action) {
    if (!owner || closing) {
        return;
    }
    if (!sign_edit_session_valid(&session)) {
        finished = 1;
        ui_keyboard_cancel();
        return;
    }
    if (action == UI_KEYBOARD_CHANGED) {
        update_text();
    } else if (action == UI_KEYBOARD_DRAW) {
        update_text();
        sign_preview_draw(owner, 0, 0, 0.0f, reinterpret_cast<void *>(render_hook.trampoline), editor.line_cursor);
    } else if (action == UI_KEYBOARD_SUBMIT || action == UI_KEYBOARD_CANCEL) {
        update_text();
        finished = 1;
    }
}

static void setup(void *screen) {
    SignScreenView *view = static_cast<SignScreenView *>(screen);
    (reinterpret_cast<SetupFn>(setup_hook.trampoline))(screen);
    view->system_keyboard = 0;
    if (view->close_button.object) {
        ui_element_set_visible(view->close_button.object, 0);
    }
    if (owner == view) {
        return;
    }
    owner = view;
    sign_editor_text_close(&editor);
    sign_edit_session_init(&session, ui_screen_game(screen), view->position, view->sign);
    keyboard_opened = finished = closing = 0;
}

static void tick(void *screen) {
    SignScreenView *view = static_cast<SignScreenView *>(screen);
    if (view != owner || closing) {
        return;
    }
    view->ticks++;
    if (!sign_edit_session_valid(&session)) {
        finished = 1;
        if (keyboard_opened && ui_keyboard_active()) {
            ui_keyboard_cancel();
            return;
        }
    }
    if (finished) {
        if (keyboard_opened && ui_keyboard_active()) {
            return;
        }
        closing = 1;
        if (sign_edit_session_valid(&session)) {
            /* native close marks the block entity dirty and sends its update packet */
            (reinterpret_cast<int (*)(void *)>(SEAM_TextEditScreen_getCaretPosition))(screen);
        } else {
            ui_screen_close(screen);
        }
        return;
    }
    if (!keyboard_opened) {
        if (!editor.accepted && !sign_editor_text_open(&editor, &session, view->line)) {
            finished = 1;
            return;
        }
        if (ui_keyboard_open(screen, editor.accepted, editor.capacity, 0, keyboard_action)) {
            keyboard_opened = 1;
            ui_keyboard_set_cursor(editor.cursor);
        }
    }
}

static void render(void *screen, int x, int y, int mask, float partial_tick) {
    if (screen == owner && !closing && !(keyboard_opened && ui_keyboard_active()) && (mask & UI_SCREEN_TOP)) {
        sign_preview_draw(screen, x, y, partial_tick, reinterpret_cast<void *>(render_hook.trampoline),
                           editor.line_cursor);
    }
}

static void destroy(void *screen) {
    if (screen == owner) {
        owner = nullptr;
        session.game = session.sign = nullptr;
        sign_editor_text_close(&editor);
        if (keyboard_opened && ui_keyboard_active()) {
            ui_keyboard_cancel();
        }
    }
    (reinterpret_cast<SetupFn>(dtor_hook.trampoline))(screen);
}

int sign_screen_install() {
    int result = hook_install_pair(&setup_hook, SEAM_TextEditScreen_setupScreen, setup, 0xE92D4FF0u, 0xE1A04000u);
    if (!result) {
        result = hook_install_pair(&render_hook, SEAM_TextEditScreen_render, render, 0xE92D4FFFu, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_pair(&tick_hook, SEAM_TextEditScreen_tick, tick, 0xE92D43F0u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_pair(&dtor_hook, SEAM_TextEditScreen_dtor, destroy, 0xE92D4070u, 0xE1A04000u);
    }
    if (!result) {
        result = sign_preview_install();
    }
    return result;
}
