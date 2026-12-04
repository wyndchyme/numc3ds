#include "text_entry_view.h"
#include "ui_form_style.h"
#include "ui_text_layout.h"
#include "ui_localize.h"
#include "ui_text_caret.h"
#include "text_entry_session.h"
#include "text_entry_state.h"
#include "ui_text_wrap.h"
#include "keyboard_ui.h"
void ui_text_entry_move_cursor(void *screen, int direction) {
    unsigned at = 0;
    unsigned previous = 0;
    unsigned next = 0;
    char line[152];
    void *font = ui_screen_font(screen);
    const char *source = ui_keyboard_state().text;
    unsigned int length;
    while ((length = ui_text_wrap_input_line(font, source, at, 372, line, sizeof(line), &next))) {
        if (ui_keyboard_state().cursor < next || next >= ui_keyboard_state().length) {
            break;
        }
        previous = at;
        at = next;
    }
    if (!length || (direction < 0 && !at) || (direction > 0 && next >= ui_keyboard_state().length)) {
        return;
    }
    unsigned prefix = ui_keyboard_state().cursor - at;
    line[prefix < length ? prefix : length] = 0;
    int column = ui_text_width(screen, line);
    unsigned target = direction < 0 ? previous : next;
    length = ui_text_wrap_input_line(font, source, target, 372, line, sizeof(line), &next);
    unsigned offset = 0;
    while (offset < length) {
        unsigned end = ui_text_next_token(line, offset);
        char saved = line[end];
        line[end] = 0;
        int width = ui_text_width(screen, line);
        line[end] = saved;
        if (width > column) {
            break;
        }
        offset = end;
    }
    ui_keyboard_session()->cursor = target + offset;
}
void ui_text_entry_view_reset() {
    UiTextEntryState *entry = ui_text_entry_state();
    if (!entry) {
        return;
    }
    auto &lines = entry->lines;
    auto &title = entry->title_cache;
    auto &header = entry->header;
    for (unsigned i = 0; i < 15; i++) {
        ui_cached_text_reset(&lines[i]);
    }
    ui_cached_text_reset(&title);
    ui_form_header_reset(&header);
}
void ui_text_entry_draw(void *screen) {
    UiTextEntryState *entry = ui_text_entry_state();
    if (!entry) {
        return;
    }
    auto &lines = entry->lines;
    auto &title = entry->title_cache;
    auto &header = entry->header;
    char line[152], label[64];
    unsigned at = 0;
    unsigned next = 0;
    unsigned row = 0;
    unsigned start = 0;
    unsigned cursor_line = 0;
    int caret_x = 12;
    int caret_y = 42;
    ui_localized_label(label, sizeof(label), ui_text_entry_title(), ui_text_entry_title());
    ui_cached_text_set(screen, &title, label);
    ui_fill(screen, 0, 0, 400, 240, &ui_form_background);
    ui_form_header(screen, 400, &title, &header);
    ui_form_field(screen, 6, 36, 388, 198, 1);
    while (
        ui_text_wrap_input_line(ui_screen_font(screen), ui_keyboard_state().text, at, 372, line, sizeof(line), &next)) {
        if (ui_keyboard_state().cursor < next || next >= ui_keyboard_state().length) {
            cursor_line = row;
            break;
        }
        at = next;
        row++;
    }
    at = 0;
    row = 0;
    start = cursor_line >= 15 ? cursor_line - 14 : 0;
    while (row < start && ui_text_wrap_input_line(ui_screen_font(screen), ui_keyboard_state().text, at, 372, line,
                                                  sizeof(line), &next)) {
        at = next;
        row++;
    }
    for (unsigned i = 0; i < 15; i++) {
        unsigned length = ui_text_wrap_input_line(ui_screen_font(screen), ui_keyboard_state().text, at, 372, line,
                                                  sizeof(line), &next);
        ui_cached_text_set(screen, &lines[i], line);
        ui_cached_text_draw(screen, &lines[i], 12, 42 + i * 12, 0, &ui_form_white);
        if (ui_keyboard_state().cursor >= at &&
            (ui_keyboard_state().cursor < next || next >= ui_keyboard_state().length)) {
            unsigned prefix = ui_keyboard_state().cursor - at;
            if (prefix > length) {
                prefix = length;
            }
            line[prefix] = 0;
            caret_x = 12 + ui_text_width(screen, line);
            caret_y = 42 + i * 12;
        }
        if (!length || next >= ui_keyboard_state().length) {
            break;
        }
        at = next;
    }
    if (ui_keyboard_cursor_visible()) {
        ui_text_caret_draw_color(screen, caret_x, caret_y, &ui_form_white);
    }
}
