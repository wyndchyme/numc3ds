#include "ui_localize.h"
#include "chat_keyboard_internal.h"
#include "../../../../shared/keyboard/keyboard_scene.h"
#include "ui_native_clip.h"
#include "ui_sprite.h"
#include "keyboard_label_mesh.h"
#include "keyboard_font.h"
#include "keyboard_prediction.h"
#include "keyboard_dictionary.h"
#include "../../../../shared/keyboard/keyboard_presentation.h"
static const Color ink = {static_cast<int>(KEYBOARD_INK_CHANNEL) / 255.f,
                          static_cast<int>(KEYBOARD_INK_CHANNEL) / 255.f,
                          static_cast<int>(KEYBOARD_INK_CHANNEL) / 255.f, 1},
                   select_color = {0.68f, 0.76f, 0.88f, 1};
static void rectangle(void *screen, int x, int y, int w, int h, float shade) {
    Color c = {shade, shade, shade, 1};
    ui_fill(screen, x, y, x + w, y + h, &c);
}
static unsigned layout_flags() {
    return chat_keyboard_layout_flags();
}
static void key(void *screen, unsigned index, const UiKeyboardKeyLayout *rect, const char *label) {
    ChatKeyboard *k = chat_keyboard;
    UiKeyboardKeyLayout bounds = keyboard_scene_button_bounds(rect, k->page, k->caps, layout_flags(), k->language);
    if (!k->buttons[index]) {
        k->buttons[index] = ui_create_button(screen, rect->id, bounds.x, bounds.y, bounds.width, bounds.height, label,
                                             1, UI_SCREEN_BOTTOM);
        ui_button_set_background_resource(k->buttons[index], keyboard_scene_symbols_resource, 1);
        ui_button_set_manual_render(k->buttons[index], 1);
    }
    UiButtonView *button = static_cast<UiButtonView *>(k->buttons[index]);
    if (!button) {
        return;
    }
    k->draw_order[k->draw_count++] = button;
    if (button->element.width != bounds.width || button->element.height != bounds.height) {
        void *layers[] = {button->normal_background, button->pressed_background, button->inactive_background};
        for (unsigned i = 0; i < 3; i++) {
            if (layers[i]) {
                (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(
                    layers[i], static_cast<float>(bounds.width), static_cast<float>(bounds.height));
            }
        }
    }
    button->id = rect->id;
    button->element.x = bounds.x;
    button->element.y = bounds.y;
    button->element.width = bounds.width;
    button->element.height = bounds.height;
    button->element.visible = button->element.active = 1;
    ui_button_set_label(button, label);
}
static void sprite(void *screen, unsigned index, const UiKeyboardSpriteLayout *rect) {
    ChatKeyboard *k = chat_keyboard;
    if (index < 4 && !(chat_keyboard->flags & UI_KEYBOARD_EXTERNAL_TEXT)) {
        return;
    }
    k->sprites[index] = ui_sprite_create_from_location(screen, keyboard_scene_symbols_resource, 1, rect->x, rect->y,
                                                       rect->width, rect->height, rect->source_x, rect->source_y,
                                                       rect->source_width, rect->source_height);
}
void chat_keyboard_layout(void *screen) {
    ChatKeyboard *k = chat_keyboard;
    k->draw_count = 0;
    for (unsigned i = 0; i < CHAT_KEYS; i++) {
        if (k->buttons[i]) {
            ui_element_set_visible(k->buttons[i], 0);
        }
    }
    for (unsigned i = 0; i < 10; i++) {
        ui_sprite_destroy(k->sprites[i]);
        k->sprites[i] = nullptr;
    }
    keyboard_scene_each_key(k->page, k->caps, layout_flags(), k->language, key, screen);
    keyboard_scene_each_visible_sprite(k->page, k->caps, layout_flags(), k->language, sprite, screen);
    keyboard_label_mesh_build(screen, k->buttons, CHAT_KEYS, k->page);
    k->candidates_dirty = 1;
    k->text_generation = ~k->editor.generation;
    k->font = ui_screen_font(screen);
    k->drawn_generation = k->layout_generation;
    ui_mesh_cache_reset(&k->background);
    ui_mesh_cache_reset(&k->focus_background);
    if (k->focused != CHAT_FOCUS_IME_BAR && (k->focused < 0 || !k->buttons[k->focused] ||
                                             !(static_cast<UiElementView *>(k->buttons[k->focused]))->visible)) {
        for (unsigned i = 0; i < CHAT_KEYS; i++) {
            if (k->buttons[i] && (static_cast<UiElementView *>(k->buttons[i]))->visible) {
                k->focused = static_cast<int>(i);
                break;
            }
        }
    }
}
static void button_enabled(void *screen, unsigned index, int x, int y, int w, int h, const char *label, int enabled) {
    ChatKeyboard *k = chat_keyboard;
    int touch_id = index < 2                  ? CHAT_HOLD_SCROLL_BASE + static_cast<int>(index)
                   : index >= 2 && index <= 4 ? CHAT_HOLD_IME_BASE + static_cast<int>(index) - 1
                                              : -1;
    index += CHAT_KEYS;
    if (index >= CHAT_KEYS + CHAT_EXTRA) {
        return;
    }
    if (!k->buttons[index]) {
        k->buttons[index] =
            ui_create_button(screen, 900 + static_cast<int>(index), x, y, w, h, "", 1, UI_SCREEN_BOTTOM);
        ui_button_set_background_resource(k->buttons[index], keyboard_scene_symbols_resource, 1);
        ui_button_set_manual_render(k->buttons[index], 1);
    }
    UiButtonView *b = static_cast<UiButtonView *>(k->buttons[index]);
    if (!b) {
        return;
    }
    if (b->element.width != w || b->element.height != h) {
        void *layers[] = {b->normal_background, b->pressed_background, b->inactive_background};
        for (unsigned i = 0; i < 3; i++) {
            if (layers[i]) {
                (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(layers[i], static_cast<float>(w),
                                                                                    static_cast<float>(h));
            }
        }
    }
    b->element.x = x;
    b->element.y = y;
    b->element.width = w;
    b->element.height = h;
    b->element.active = enabled != 0;
    int pressed = enabled && k->touching && k->held_id == touch_id && touch_id >= 0;
    b->dragging = static_cast<u8>(pressed);
    ui_button_draw_native(screen, b, pressed ? k->touch_x : -1, pressed ? k->touch_y : -1);
    if (label && label[0]) {
        int text_x, text_y;
        keyboard_font_label_origin(screen, label, x, y, w, h, &text_x, &text_y);
        static constexpr Color disabled_ink = {0.5f, 0.5f, 0.5f, 1};
        keyboard_font_draw(screen, label, text_x, text_y, enabled ? &ink : &disabled_ink);
    }
}
static void button(void *screen, unsigned index, int x, int y, int w, int h, const char *label) {
    button_enabled(screen, index, x, y, w, h, label, 1);
}
static void text_layout(void *screen) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    if (!k->converting && k->text_generation == e->generation) {
        KeyboardTextPosition position = e->cursor < k->count ? k->positions[e->cursor] : k->pen;
        k->first = keyboard_textbox_view_layout(&k->view, position.row, k->rows, 0);
        return;
    }
    KeyboardTextPosition pen;
    keyboard_textbox_reset(&pen);
    k->count = 0;
    const char *shown = nullptr;
    char temp[5];
    unsigned at = 0;
    if (k->converting) {
        unsigned size = 0;
        for (unsigned i = 0; i < k->range_start; i++) {
            size += keyboard_utf8_encode(e->text[i], k->preview + size);
        }
        const char *converted = ime_conversion_text(chat_keyboard_ime());
        unsigned n = text_len(converted);
        cp(k->preview + size, converted, n);
        size += n;
        for (unsigned i = k->range_end; i < e->length; i++) {
            size += keyboard_utf8_encode(e->text[i], k->preview + size);
        }
        k->preview[size] = 0;
        shown = k->preview;
    }
    unsigned total = shown ? text_len(shown) : e->length;
    while (at < total && k->count < k->glyph_capacity) {
        unsigned n = 0;
        unsigned code = shown ? keyboard_utf8_decode(shown + at, &n) : e->text[at];
        if (shown && !n) {
            break;
        }
        at += shown ? n : 1;
        n = keyboard_utf8_encode(code, temp);
        temp[n] = 0;
        int width = code == '\n' ? 0 : keyboard_font_width(screen, temp);
        k->codepoints[k->count] = code;
        k->widths[k->count] = width;
        k->positions[k->count++] = keyboard_textbox_step(&pen, width, code == '\n');
    }
    k->pen = pen;
    k->rows = pen.row + 1;
    unsigned caret = e->cursor;
    if (k->converting) {
        caret = k->range_start;
        unsigned active = static_cast<unsigned>(ime_segment_active(chat_keyboard_ime()));
        for (unsigned i = 0; i <= active && i < ime_segment_count(chat_keyboard_ime()); i++) {
            const char *text = ime_segment_text(chat_keyboard_ime(), i);
            while (text && *text) {
                unsigned n;
                keyboard_utf8_decode(text, &n);
                if (!n) {
                    break;
                }
                text += n;
                caret++;
            }
        }
    }
    KeyboardTextPosition position = caret < k->count ? k->positions[caret] : pen;
    int edited = k->view.rows != k->rows || k->query_generation != e->generation;
    k->first = keyboard_textbox_view_layout(&k->view, position.row, k->rows, edited);
    k->text_generation = k->converting ? ~e->generation : e->generation;
}
static void textbox(void *screen) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    text_layout(screen);
    rectangle(screen, 0, 0, 320, 59, static_cast<int>(KEYBOARD_FIELD_CHANNEL) / 255.f);
    rectangle(screen, 0, 0, 320, 1, 0.48f);
    rectangle(screen, 0, 1, 320, 1, 1);
    for (int row = 1; row <= 3; row++) {
        rectangle(screen, 0, 4 + row * 18 - 1, 286, 1, 0.82f);
    }
    for (int x = 275; x < 286; x++) {
        rectangle(screen, x, 2, 1, 56, 0.94f - (x - 275) * 0.014f);
    }
    /* the recessed field edge spans the suggestion well and both scroll keys */
    rectangle(screen, 0, 57, 320, 1, 0.82f);
    rectangle(screen, 0, 58, 320, 1, 0.48f);
    for (unsigned i = 0; i < 2; i++) {
        int x = keyboard_textbox_control(i, 0), y = keyboard_textbox_control(i, 1), w = keyboard_textbox_control(i, 2),
            h = keyboard_textbox_control(i, 3);
        int enabled = i ? k->first + 3 < k->rows : k->first > 0;
        int left = x + (w - 11) / 2;
        int top = y + (h - 6) / 2;
        button_enabled(screen, i, x, y, w, h, "", enabled);
        for (int row = 0; row < 6; row++) {
            int half = i ? 5 - row : row;
            rectangle(screen, left + 5 - half, top + row, half * 2 + 1, 1, enabled ? 0.33f : 0.69f);
        }
    }
    int thumb = keyboard_textbox_view_thumb(&k->view, 3);
    if (thumb) {
        rectangle(screen, 280, keyboard_textbox_view_thumb(&k->view, 1), 3, thumb, 0.51f);
    }
    {
        UiNativeClipScope scope(UiRect{20, 4, 250, 54});
        char line[512];
        unsigned start = 0;
        unsigned end = 0;
        if (e->start != e->end) {
            start = e->start;
            end = e->end;
        }
        if (k->converting) {
            start = k->range_start;
            unsigned active = static_cast<unsigned>(ime_segment_active(chat_keyboard_ime()));
            for (unsigned i = 0; i < active; i++) {
                const char *part = ime_segment_text(chat_keyboard_ime(), i);
                while (part && *part) {
                    unsigned n;
                    keyboard_utf8_decode(part, &n);
                    if (!n) {
                        break;
                    }
                    part += n;
                    start++;
                }
            }
            end = start;
            const char *converted = ime_segment_text(chat_keyboard_ime(), active);
            while (converted && *converted) {
                unsigned n;
                keyboard_utf8_decode(converted, &n);
                if (!n) {
                    break;
                }
                converted += n;
                end++;
            }
        }
        for (int row = k->first; row < k->first + 3; row++) {
            unsigned size = 0;
            int left = 20;
            int select_left = -1;
            int select_right = 0;
            int compose_left = -1;
            int compose_right = 0;
            for (unsigned i = 0; i < k->count; i++) {
                if (k->positions[i].row == row) {
                    int x = k->positions[i].x;
                    if (i >= start && i < end) {
                        if (select_left < 0) {
                            select_left = x;
                        }
                        select_right = x + (k->widths[i] ? k->widths[i] : 6);
                    }
                    if (e->composing && i >= e->composition_start && i < e->composition_end) {
                        if (compose_left < 0) {
                            compose_left = x;
                        }
                        compose_right = x + k->widths[i];
                    }
                    if (k->codepoints[i] != '\n' && size + 4 < sizeof(line)) {
                        if (!size) {
                            left = x;
                        }
                        size += keyboard_utf8_encode(k->codepoints[i], line + size);
                    }
                }
            }
            int y = 4 + (row - k->first) * 18;
            if (select_left >= 0) {
                ui_fill(screen, select_left, y, select_right, y + 16, &select_color);
            }
            if (compose_left >= 0) {
                rectangle(screen, compose_left, y + 16, compose_right - compose_left, 1, 0.2f);
            }
            line[size] = 0;
            if (size) {
                keyboard_font_draw(screen, line, left, 4 + (row - k->first) * 18 + 7, &ink);
            }
        }
        unsigned caret = k->converting ? end : e->cursor;
        KeyboardTextPosition cursor = caret < k->count ? k->positions[caret] : k->pen;
        if (chat_keyboard_cursor_visible() && e->start == e->end && cursor.row >= k->first &&
            cursor.row < k->first + 3) {
            rectangle(screen, cursor.x, 4 + (cursor.row - k->first) * 18, 1, 16,
                      static_cast<int>(KEYBOARD_CARET_CHANNEL) / 255.f);
        }
    }
    for (unsigned i = 0; i < 2; i++) {
        k->handle_x[i] = k->handle_y[i] = -100;
        if (e->start == e->end || k->converting) {
            continue;
        }
        unsigned index = i ? e->end : e->start;
        KeyboardTextPosition point = index < k->count ? k->positions[index] : k->pen;
        if (point.row < k->first || point.row >= k->first + 3) {
            continue;
        }
        int y = 4 + (point.row - k->first) * 18 + 16;
        if (y > 55) {
            y = 55;
        }
        k->handle_x[i] = point.x;
        k->handle_y[i] = y;
        ui_fill(screen, point.x, y - 12, point.x + 1, y, &select_color);
        ui_fill(screen, point.x - 3, y, point.x + 4, y + 3, &select_color);
    }
}
static void suggestions(void *screen) {
    ChatKeyboard *k = chat_keyboard;
    void *ime = chat_keyboard_ime();
    UiKeyboardKeyLayout bar = keyboard_scene_suggestion_bounds(k->page, k->caps, layout_flags(), k->language);
    ime_bar_bounds(ime, bar.x, bar.y, bar.width, bar.height);
    if (k->candidates_dirty) {
        for (unsigned i = 0; i < static_cast<unsigned>(ime_count(ime)); i++) {
            ime_bar_width(ime, i, keyboard_font_width(screen, ime_candidate(ime, i)));
        }
        k->candidates_dirty = 0;
    }
    ime_bar_layout(ime);
    int convert = ime_bar_control(ime, 1, 2);
    int left = bar.x + convert;
    int right = ime_bar_control(ime, 2, 0);
    if (convert) {
        char label[24];
        ui_localized_label(label, sizeof(label), "numc3ds.keyboard.convert", "Conv.");
        button(screen, 2, bar.x, bar.y, convert + 2, bar.height + 2,
               keyboard_language_is_japanese(k->language) ? "変換" : label);
    }
    rectangle(screen, left, bar.y, right - left, bar.height + 2, 0.66f);
    rectangle(screen, left, bar.y, 1, bar.height + 2, 0.1f);
    rectangle(screen, left + 1, bar.y + 1, 1, bar.height + 1, 0.36f);
    rectangle(screen, left, bar.y, right - left, 1, 0.1f);
    rectangle(screen, left, bar.y + 1, right - left, 1, 0.36f);
    for (unsigned i = 0; i < static_cast<unsigned>(ime_bar_count(ime)); i++) {
        int index = ime_bar_value(ime, i, 0);
        int x = ime_bar_value(ime, i, 1);
        int w = ime_bar_value(ime, i, 3);
        if (i) {
            rectangle(screen, x, bar.y + 4, 1, bar.height - 6, 0.48f);
        }
        if (index == ime_bar_highlight(ime, !k->touching && k->focused == CHAT_FOCUS_IME_BAR)) {
            rectangle(screen, x + 2, bar.y + 2, w - 2, bar.height - 2, 0.94f);
        }
        {
            UiNativeClipScope scope(UiRect{x + 2, bar.y + 2, w - 2, bar.height - 2});
            keyboard_font_draw(screen, ime_candidate(ime, index), x + 6, keyboard_candidate_y(bar.y, bar.height + 2),
                               &ink);
        }
    }
    for (unsigned i = 2; i < 4; i++) {
        button_enabled(screen, i + 1, ime_bar_control(ime, i, 0), bar.y, bar.height + (i == 2 ? 2 : 0), bar.height + 2,
                       i == 2 ? "<" : ">", ime_bar_can_scroll(ime));
    }
}
void chat_keyboard_render_bottom(void *screen, int, int) {
    ChatKeyboard *k = chat_keyboard;
    keyboard_dictionary_poll(chat_keyboard_ime());
    if (keyboard_prediction_poll()) {
        k->query_generation = ~k->editor.generation;
    }
    unsigned generation = k->layout_generation;
    if (k->drawn_generation != generation || k->font != ui_screen_font(screen)) {
        chat_keyboard_layout(screen);
        k->drawn_generation = generation;
    }
    rectangle(screen, 0, 0, 320, 240, 139 / 255.0f);
    if (!(k->flags & UI_KEYBOARD_EXTERNAL_TEXT)) {
        textbox(screen);
    }
    chat_keyboard_query();
    if (chat_keyboard_dictionary_enabled()) {
        suggestions(screen);
    }
    void *pressed = k->focused >= 0 && ((k->touching && k->held_id >= 0 && k->held_id < CHAT_HOLD_SCROLL_BASE) ||
                                        k->controller_confirm)
                        ? k->buttons[k->focused]
                        : nullptr;
    ui_buttons_draw_native_cached(&k->background, k->draw_order, k->draw_count, pressed);
    if (pressed != k->pressed_button) {
        ui_mesh_cache_reset(&k->focus_background);
        k->pressed_button = pressed;
    }
    if (pressed) {
        ui_button_draw_background_cached(&k->focus_background, pressed, 1);
    }
    keyboard_label_mesh_draw(&ink);
    for (unsigned i = 0; i < 10; i++) {
        ui_sprite_draw(k->sprites[i]);
    }
    if (!k->language_menu && !k->touch.menu && k->focused >= 0 && k->buttons[k->focused]) {
        ui_button_draw_highlight(screen, k->buttons[k->focused]);
    }
    if (k->language_menu) {
        chat_keyboard_language_draw(screen, button);
    }
    if (k->touch.menu) {
        for (unsigned i = 0; i < 4; i++) {
            static const char *en[] = {"Copy", "Cut", "Paste", "All"};
            static const char *jp[] = {"コピー", "切取", "貼付", "全選択"};
            static const char *keys[] = {"numc3ds.keyboard.copy", "numc3ds.keyboard.cut",
                                         "numc3ds.keyboard.paste", "numc3ds.keyboard.selectAll"};
            char label[24];
            ui_localized_label(label, sizeof(label), keys[i], en[i]);
            button(screen, 7 + i, keyboard_text_menu_rect(k->menu_x, k->menu_y, i, 0),
                   keyboard_text_menu_rect(k->menu_x, k->menu_y, i, 1), 54 + (i < 3 ? 2 : 0), 22,
                   keyboard_language_is_japanese(k->language) ? jp[i] : label);
        }
    }
}
