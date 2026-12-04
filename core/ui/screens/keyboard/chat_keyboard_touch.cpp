#include "ui_heap.h"
#include "../../../../diagnostics/messages.h"
#include "chat_keyboard_internal.h"
#include "keyboard_sound.h"
#include "keyboard_dictionary.h"
#include "../../../../shared/keyboard/keyboard_scene.h"
#include "../../../../shared/keyboard/keyboard_actions.h"
constinit static KeyboardTextClipboard clipboard{};
static int hit(int x, int y, int left, int top, int width, int height) {
    return x >= left && x < left + width && y >= top && y < top + height;
}
static unsigned flags() {
    return chat_keyboard_layout_flags();
}
static void action(void *context, int id, const char *operation, const char *text) {
    int wanted = *static_cast<int *>(context);
    if (id != wanted) {
        return;
    }
    if (streq(operation, "space")) {
        chat_keyboard_ime_space();
    } else {
        chat_keyboard_action(operation, text, id);
    }
}
void chat_keyboard_key(int id) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || chat_keyboard->state.keyboard_closing) {
        return;
    }
    if (id == KEYBOARD_KEY_TAB && !(k->flags & UI_KEYBOARD_ALLOW_TAB)) {
        return;
    }
    if (id != KEYBOARD_KEY_BACKSPACE) {
        keyboard_sound_play_key(k->screen.object);
    }
    k->touch.menu = 0;
    if (id == KEYBOARD_KEY_LANGUAGE) {
        keyboard_dictionary_scan();
        if (k->converting) {
            chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
            if (k->converting) {
                return;
            }
        }
        k->language_menu = k->language_menu ? 0 : static_cast<int>(k->language) + 1;
        return;
    }
    unsigned old_page = k->page;
    unsigned old_caps = k->caps;
    if (id == KEYBOARD_KEY_ALPHABET) {
        k->page = 0;
    } else if (id == KEYBOARD_KEY_MORE) {
        k->page = keyboard_language_is_japanese(k->language) ? 12 : 1;
    } else if (id == KEYBOARD_KEY_CYRILLIC && k->language == KEYBOARD_LANGUAGE_RUSSIAN) {
        k->page = KEYBOARD_PAGE_CYRILLIC;
    } else if (id == KEYBOARD_KEY_SYMBOL) {
        k->page = 7;
    } else if (id == KEYBOARD_KEY_SHIFT) {
        k->caps = k->caps == 1 ? 0 : 1;
    } else if (id == KEYBOARD_KEY_ROMAJI_MODE) {
        if (k->page == 18) {
            k->page = 19;
        } else if (k->page == 19) {
            k->page = 0;
        } else {
            k->page = 18;
        }
    } else if (id == KEYBOARD_KEY_HIRAGANA || id == KEYBOARD_KEY_KATAKANA) {
        k->page = id == KEYBOARD_KEY_HIRAGANA ? 12 : 13;
    } else if (id == KEYBOARD_KEY_SMALL_KANA && k->page >= 12) {
        k->caps = k->caps ? 0 : 1;
        k->layout_generation++;
        chat_keyboard_action("small", "", id);
        return;
    } else if (id == KEYBOARD_KEY_CAPS &&
               (k->page < 7 || k->page == 18 || k->page == 19 || k->page == KEYBOARD_PAGE_CYRILLIC)) {
        k->caps = k->caps == 2 ? 0 : 2;
    } else if (id == KEYBOARD_KEY_PAGE_NEXT_GROUP) {
        unsigned first = keyboard_layout_page_first(k->page);
        unsigned count = keyboard_layout_page_total(k->page);
        k->page = first + (k->page - first + 1) % count;
    } else if (id == KEYBOARD_KEY_PAGE_PREVIOUS && k->page > keyboard_layout_page_first(k->page)) {
        k->page--;
    } else if (id == KEYBOARD_KEY_PAGE_NEXT &&
               k->page + 1 < keyboard_layout_page_first(k->page) + keyboard_layout_page_total(k->page)) {
        k->page++;
    }
    if (k->page != old_page) {
        k->caps = 0;
    }
    if (k->page != old_page || k->caps != old_caps) {
        keyboard_editor_commit(&k->editor);
        k->layout_generation++;
        k->query_generation = ~k->editor.generation;
        return;
    }
    keyboard_each_input(k->page, k->caps, flags(), k->language, action, &id);
}
static int text_hit(int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardTextHit metric;
    keyboard_text_hit_begin(&metric, x, y, k->first);
    for (unsigned i = 0; i < k->count; i++) {
        keyboard_text_hit_feed(&metric, i, k->positions[i].x, k->positions[i].row, k->widths[i], k->codepoints[i]);
    }
    return keyboard_text_hit_end(&metric, k->count, k->pen.x, k->pen.row);
}
static void touch(unsigned event, int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    int index = text_hit(x, y);
    KeyboardTextWord word;
    keyboard_text_word_begin(&word, static_cast<unsigned>(index));
    for (unsigned i = 0; i < k->count; i++) {
        keyboard_text_word_feed(&word, k->codepoints[i]);
    }
    keyboard_text_word_end(&word);
    int handle = event == KEYBOARD_TOUCH_DOWN
                     ? keyboard_text_handle_hit(x, y, k->handle_x[0], k->handle_y[0], k->handle_x[1], k->handle_y[1])
                     : -1;
    keyboard_text_touch_event(&k->touch, event, x, y, index, chat_keyboard_time(), handle, static_cast<int>(word.start),
                              static_cast<int>(word.end), static_cast<int>(e->length), static_cast<int>(e->start),
                              static_cast<int>(e->end), static_cast<int>(e->cursor));
    if (k->touch.mode != 2 && (event == KEYBOARD_TOUCH_UP || event == KEYBOARD_TOUCH_CANCEL || k->touch.mode == 1)) {
        if (e->composing) {
            keyboard_editor_commit(e);
        }
        unsigned old = e->generation;
        keyboard_editor_select(e, k->touch.start, k->touch.end, k->touch.caret);
        if (old != e->generation) {
            k->query_generation = ~e->generation;
            chat_keyboard_notify(UI_KEYBOARD_CHANGED);
        }
    }
    if (k->touch.scroll) {
        keyboard_textbox_view_scroll(&k->view, k->touch.scroll);
    }
    if (event == KEYBOARD_TOUCH_UP && k->touch.menu) {
        k->menu_x = x;
        k->menu_y = y;
    }
}
static void menu(int item) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    k->touch.menu = 0;
    if (item < 2) {
        if (e->start == e->end) {
            return;
        }
        unsigned size = 0;
        char encoded[4];
        for (unsigned i = e->start; i < e->end; i++) {
            size += keyboard_utf8_encode(e->text[i], encoded);
        }
        if (size >= KEYBOARD_CLIPBOARD_CAPACITY) {
            return;
        }
        char *data = static_cast<char *>(ui_heap_alloc(size + 1));
        if (!data) {
            return;
        }
        size = 0;
        for (unsigned i = e->start; i < e->end; i++) {
            size += keyboard_utf8_encode(e->text[i], data + size);
        }
        data[size] = 0;
        int copied = keyboard_text_clipboard_set(&clipboard, data, size);
        ui_heap_free(data);
        if (copied < 0) {
            return;
        }
        if (item == 1) {
            keyboard_editor_replace(e, e->start, e->end, "");
        }
    } else if (item == 2) {
        keyboard_editor_commit(e);
        if (keyboard_editor_replace(e, e->start, e->end, clipboard.text) < 0) {
            return;
        }
    } else {
        keyboard_editor_select(e, 0, e->length, e->length);
    }
    chat_keyboard_notify(UI_KEYBOARD_CHANGED);
}
void chat_keyboard_touch_down(void *, int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || chat_keyboard->state.keyboard_closing) {
        return;
    }
    k->touching = 1;
    k->touch_x = x;
    k->touch_y = y;
    if (k->focused == CHAT_FOCUS_IME_BAR) {
        k->focused = CHAT_FOCUS_NONE;
    }
    k->held_id = CHAT_HOLD_NONE;
    ime_bar_touch(chat_keyboard_ime(), KEYBOARD_TOUCH_CANCEL, 0, 0);
    k->repeat_time = chat_keyboard_time() + 400;
    if (k->touch.menu) {
        int item = keyboard_text_menu_hit(x, y, k->menu_x, k->menu_y);
        k->touch.menu = 0;
        if (item >= 0) {
            keyboard_sound_play_key(k->screen.object);
            menu(item);
            k->held_id = CHAT_HOLD_MENU;
            return;
        }
    }
    if (k->language_menu) {
        int language = chat_keyboard_language_hit(x, y);
        if (language >= 0) {
            keyboard_sound_play_key(k->screen.object);
            chat_keyboard_select_language(language);
        }
        k->language_menu = 0;
        k->held_id = CHAT_HOLD_MENU;
        return;
    }
    int scroll = k->flags & UI_KEYBOARD_EXTERNAL_TEXT ? -1 : keyboard_textbox_hit_control(x, y);
    if (scroll >= 0) {
        int first = k->view.first;
        keyboard_textbox_view_scroll(&k->view, scroll ? 1 : -1);
        if (first != k->view.first) {
            keyboard_sound_play_key(k->screen.object);
        }
        k->held_id = CHAT_HOLD_SCROLL_BASE + scroll;
        return;
    }
    if (!(k->flags & UI_KEYBOARD_EXTERNAL_TEXT) && keyboard_textbox_hit_text(x, y)) {
        if (k->converting) {
            chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
        }
        touch(KEYBOARD_TOUCH_DOWN, x, y);
        return;
    }
    void *ime = chat_keyboard_ime();
    for (unsigned i = 1; chat_keyboard_dictionary_enabled() && i < 4; i++) {
        if (hit(x, y, ime_bar_control(ime, i, 0), ime_bar_control(ime, i, 1), ime_bar_control(ime, i, 2),
                ime_bar_control(ime, i, 3))) {
            k->held_id = CHAT_HOLD_IME_BASE + static_cast<int>(i);
            return;
        }
    }
    int candidate = chat_keyboard_dictionary_enabled() ? ime_bar_touch(ime, KEYBOARD_TOUCH_DOWN, x, y) : -1;
    if (candidate >= 0) {
        k->held_id = CHAT_HOLD_CANDIDATE_BASE + candidate;
        return;
    }
    for (unsigned i = 0; i < CHAT_KEYS; i++) {
        UiButtonView *b = static_cast<UiButtonView *>(k->buttons[i]);
        if (b && b->element.visible && hit(x, y, b->element.x, b->element.y, b->element.width, b->element.height)) {
            k->focused = static_cast<int>(i);
            k->held_id = b->id;
            if (b->id == KEYBOARD_KEY_BACKSPACE) {
                chat_keyboard_key(KEYBOARD_KEY_BACKSPACE);
            }
            return;
        }
    }
}
void chat_keyboard_touch_release(void *, int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || !k->touching) {
        return;
    }
    k->touching = 0;
    if (k->touch.active) {
        touch(KEYBOARD_TOUCH_UP, x, y);
        return;
    }
    int id = k->held_id;
    k->held_id = CHAT_HOLD_NONE;
    if (id >= CHAT_HOLD_CANDIDATE_BASE) {
        int candidate = ime_bar_touch(chat_keyboard_ime(), KEYBOARD_TOUCH_UP, x, y);
        if (candidate >= 0) {
            keyboard_sound_play_key(k->screen.object);
            chat_keyboard_pick(candidate, 0);
        }
        return;
    }
    if (id == CHAT_HOLD_IME_CONVERT) {
        if (!hit(x, y, ime_bar_control(chat_keyboard_ime(), 1, 0), ime_bar_control(chat_keyboard_ime(), 1, 1),
                 ime_bar_control(chat_keyboard_ime(), 1, 2), ime_bar_control(chat_keyboard_ime(), 1, 3))) {
            return;
        }
        keyboard_sound_play_key(k->screen.object);
        chat_keyboard_ime_space();
        return;
    }
    if (id == CHAT_HOLD_IME_PREVIOUS || id == CHAT_HOLD_IME_NEXT) {
        unsigned control = static_cast<unsigned>(id - CHAT_HOLD_IME_BASE);
        if (!hit(x, y, ime_bar_control(chat_keyboard_ime(), control, 0),
                 ime_bar_control(chat_keyboard_ime(), control, 1), ime_bar_control(chat_keyboard_ime(), control, 2),
                 ime_bar_control(chat_keyboard_ime(), control, 3))) {
            return;
        }
        if (ime_bar_can_scroll(chat_keyboard_ime())) {
            keyboard_sound_play_key(k->screen.object);
            ime_bar_scroll(chat_keyboard_ime(), id == CHAT_HOLD_IME_PREVIOUS ? -1 : 1);
        }
        return;
    }
    if (id >= 0 && id < CHAT_HOLD_SCROLL_BASE && id != KEYBOARD_KEY_BACKSPACE) {
        if (id == KEYBOARD_KEY_SUBMIT) {
            diagnostic_message(DIAGNOSTIC_KEYBOARD_SEND_HIT);
        }
        chat_keyboard_key(id);
    }
}
void chat_keyboard_touch_update(int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    if (!k->touching) {
        return;
    }
    k->touch_x = x;
    k->touch_y = y;
    if (k->touch.active) {
        if (x != k->touch.x || y != k->touch.y) {
            touch(KEYBOARD_TOUCH_MOVE, x, y);
        }
        touch(KEYBOARD_TOUCH_TICK, x, y);
        return;
    }
    if (k->held_id >= CHAT_HOLD_CANDIDATE_BASE) {
        ime_bar_touch(chat_keyboard_ime(), KEYBOARD_TOUCH_MOVE, x, y);
        return;
    }
    unsigned now = chat_keyboard_time();
    if (static_cast<int>(now - k->repeat_time) < 0) {
        return;
    }
    k->repeat_time = now + 80;
    if (k->held_id == CHAT_HOLD_SCROLL_UP || k->held_id == CHAT_HOLD_SCROLL_DOWN) {
        unsigned control = static_cast<unsigned>(k->held_id - CHAT_HOLD_SCROLL_BASE);
        if (!hit(x, y, keyboard_textbox_control(control, 0), keyboard_textbox_control(control, 1),
                 keyboard_textbox_control(control, 2), keyboard_textbox_control(control, 3))) {
            return;
        }
    }
    if (k->held_id == KEYBOARD_KEY_BACKSPACE) {
        chat_keyboard_key(KEYBOARD_KEY_BACKSPACE);
    } else if (k->held_id == CHAT_HOLD_SCROLL_UP || k->held_id == CHAT_HOLD_SCROLL_DOWN) {
        keyboard_textbox_view_scroll(&k->view, k->held_id == CHAT_HOLD_SCROLL_UP ? -1 : 1);
    }
}
