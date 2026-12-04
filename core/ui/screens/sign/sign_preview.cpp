#include "keyboard_ui.h"
#include "ui/framework/ui_resource_views.h"
#include "ui_heap.h"
#include "../../../seams.h"
#include "sign_preview.h"
#include "hook_manager.h"
#include "state.h"
#include "ui_text_caret.h"
#include "ui_types.h"
#include "../keyboard/keyboard_ui.h"

using NativeSignTextDraw = void (*)(void *, const u32 *, const Color *, int, float, float, int, void *, int);
constinit static void *preview_screen{};
constinit static unsigned preview_cursor{};

static int line_height(void *font, const u32 *text) {
    int height = (reinterpret_cast<int (*)(void *, const u32 *)>(SEAM_Font_getLineHeight))(font, text);
    int minimum = (static_cast<UiFontView *>(font))->minimum_glyph;
    return height < minimum ? minimum : height;
}

static void draw_selected_line(void *font, const u32 *text, const Color *color, int style, float x, float y,
                               int literal, void *material, int cursor) {
    (reinterpret_cast<NativeSignTextDraw>(SEAM_Font_draw))(font, text, color, style, x, y, literal, material, cursor);
    if (!preview_screen || !ui_keyboard_owned_by(preview_screen) || !ui_keyboard_cursor_visible()) {
        return;
    }
    unsigned int length = text_len(*reinterpret_cast<const char *const *>(text));
    unsigned int at = preview_cursor < length ? preview_cursor : length;
    char *prefix = static_cast<char *>(ui_heap_alloc(at + 1));
    if (!prefix) {
        return;
    }
    cp(prefix, *reinterpret_cast<const char *const *>(text), at);
    prefix[at] = 0;
    u32 value;
    make_str(&value, prefix);
    int width = (reinterpret_cast<TextWidth>(SEAM_TextWidth))(font, &value, 1, 1.0f);
    drop_str(&value);
    ui_heap_free(prefix);
    /* match Font_draw's pixel rounding before adding the measured prefix */
    ui_text_caret_draw_font(preview_screen, font, static_cast<int>(x + 0.5f) + width, static_cast<int>(y + 0.5f));
}

void sign_preview_draw(void *screen, int x, int y, float tick, void *renderer, unsigned cursor) {
    preview_screen = screen;
    preview_cursor = cursor;
    (reinterpret_cast<void (*)(void *, int, int, int, float)>(renderer))(screen, x, y, UI_SCREEN_TOP, tick);
    preview_screen = nullptr;
}

int sign_preview_install() {
    int result = hook_manager_patch_call(SEAM_TextEditScreen_render_lineHeightCall, 0xEB0A8C48u,
                                         reinterpret_cast<u32>(line_height));
    if (!result) {
        result = hook_manager_patch_call(SEAM_TextEditScreen_render_selectedLineHeightCall, 0xEB0A8C19u,
                                         reinterpret_cast<u32>(line_height));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_TextEditScreen_render_selectedLineDrawCall, 0xEB0A92D9u,
                                         reinterpret_cast<u32>(draw_selected_line));
    }
    return result;
}
