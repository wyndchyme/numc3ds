#include "ui/framework/ui_resource_views.h"
#include "ui_heap.h"
#include "../../../../diagnostics/messages.h"
#include "chat_keyboard_internal.h"
#include "text_entry_view.h"
#include <memory>
#include "../../../../shared/keyboard/ime/ime_word_span.h"
#include "keyboard_input.h"
#include "ui_screen_vtables.h"
#include "ui_sprite.h"
#include "keyboard_label_mesh.h"
#include "keyboard_font.h"
#include "keyboard_sound.h"
#include "../../../../shared/keyboard/keyboard_layout_flags.h"
#include "../../../localization/current_language.h"
#include "keyboard_dictionary.h"
#include "../../../util/console_model.h"
ChatKeyboard *chat_keyboard;
constinit static void *screen_vtable{};
/* chat keyboards pass their Tab and command permissions straight through as layout flags */
static_assert(static_cast<int>(UI_KEYBOARD_ALLOW_TAB) == static_cast<int>(KEYBOARD_LAYOUT_ALLOW_TAB) &&
                  static_cast<int>(UI_KEYBOARD_ALLOW_COMMAND) == static_cast<int>(KEYBOARD_LAYOUT_ALLOW_COMMAND),
              "Keyboard permission flags match the layout flags");

unsigned chat_keyboard_layout_flags() {
    unsigned flags = chat_keyboard->flags;
    return (flags & UI_KEYBOARD_CHAT ? flags & (UI_KEYBOARD_ALLOW_TAB | UI_KEYBOARD_ALLOW_COMMAND) : 0) |
           (flags & UI_KEYBOARD_EXTERNAL_TEXT ? 0 : KEYBOARD_LAYOUT_TEXTBOX_BLOCKOUT) |
           (chat_keyboard_dictionary_enabled() ? 0 : KEYBOARD_LAYOUT_NO_DICTIONARY);
}
unsigned chat_keyboard_time() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}
int chat_keyboard_active() {
    return chat_keyboard && chat_keyboard->state.active &&
           chat_keyboard->screen.object == chat_keyboard->state.keyboard_screen;
}
int chat_keyboard_owned_by(void *owner) {
    return chat_keyboard_active() && chat_keyboard->owner == owner;
}
int chat_keyboard_cursor_visible() {
    return chat_keyboard && ((chat_keyboard_time() - chat_keyboard->blink_start) % 1000) < 500;
}
void chat_keyboard_set_command_access(int allowed) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || !(k->flags & UI_KEYBOARD_CHAT)) {
        return;
    }
    unsigned flags = k->flags & ~(UI_KEYBOARD_ALLOW_TAB | UI_KEYBOARD_ALLOW_COMMAND);
    if (allowed) {
        flags |= UI_KEYBOARD_ALLOW_TAB | UI_KEYBOARD_ALLOW_COMMAND;
    }
    if (flags != k->flags) {
        k->flags = flags;
        k->layout_generation++;
    }
}
void chat_keyboard_sync() {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    KeyboardEditor *e = &k->editor;
    chat_keyboard->state.length =
        keyboard_editor_text(e, chat_keyboard->state.text, chat_keyboard->state.input_limit + 1);
    unsigned bytes = 0;
    char temp[4];
    for (unsigned i = 0; i < e->cursor; i++) {
        bytes += keyboard_utf8_encode(e->text[i], temp);
    }
    chat_keyboard->state.cursor = bytes;
}
void chat_keyboard_import() {
    ChatKeyboard *k = chat_keyboard;
    unsigned cursor = 0;
    unsigned at = 0;
    unsigned n;
    while (at < chat_keyboard->state.cursor && chat_keyboard->state.text[at]) {
        keyboard_utf8_decode(chat_keyboard->state.text + at, &n);
        if (!n) {
            break;
        }
        at += n;
        cursor++;
    }
    keyboard_editor_set(&k->editor, chat_keyboard->state.text);
    k->editor.cursor = cursor;
    k->editor.start = k->editor.end = cursor;
    k->query_generation = ~k->editor.generation;
    k->blink_start = chat_keyboard_time();
    k->touch.menu = 0;
}
void chat_keyboard_notify(int action) {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    chat_keyboard_sync();
    if (action == UI_KEYBOARD_CHANGED) {
        k->blink_start = chat_keyboard_time();
    }
    if (k->callback) {
        k->callback(k->screen.object, action);
    }
    if (action == UI_KEYBOARD_TAB || action == UI_KEYBOARD_UP || action == UI_KEYBOARD_DOWN) {
        chat_keyboard_import();
    }
}
void chat_keyboard_set_text(const char *text) {
    if (chat_keyboard_active() && keyboard_editor_set(&chat_keyboard->editor, text ? text : "") == 0) {
        chat_keyboard->converting = 0;
        chat_keyboard->context_end = ~0u;
        chat_keyboard->touch.menu = 0;
        ime_context_reset(chat_keyboard_ime());
        ime_query(chat_keyboard_ime(), "", 0, 0);
        chat_keyboard->query_generation = ~chat_keyboard->editor.generation;
        chat_keyboard_notify(UI_KEYBOARD_CHANGED);
    }
}
static void close_keyboard(int submit) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || chat_keyboard->state.keyboard_closing) {
        return;
    }
    if (submit && k->converting) {
        k->candidates_dirty = 1;
        chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
        if (k->converting) {
            return;
        }
    }
    if (submit) {
        if (k->editor.generation != k->initial_generation) {
            chat_keyboard_learn_word(k->editor.length);
        }
        keyboard_editor_commit(&k->editor);
        if (k->editor.error) {
            return;
        }
    } else {
        k->converting = 0;
        k->editor.composing = 0;
        ime_context_reset(chat_keyboard_ime());
    }
    chat_keyboard_sync();
    chat_keyboard->state.keyboard_closing = 1;
    ui_screen_close(k->screen.object);
    if (submit) {
        diagnostic_message(DIAGNOSTIC_KEYBOARD_SUBMIT_CALLBACK);
    }
    chat_keyboard_notify(submit ? UI_KEYBOARD_SUBMIT : UI_KEYBOARD_CANCEL);
}
void chat_keyboard_cancel() {
    if (chat_keyboard_active()) {
        close_keyboard(0);
    }
}
void chat_keyboard_action(const char *operation, const char *text, int id) {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    KeyboardEditor *e = &k->editor;
    k->touch.menu = 0;
    if ((k->flags & UI_KEYBOARD_EXTERNAL_TEXT) && (streq(operation, "up") || streq(operation, "down"))) {
        keyboard_editor_commit(e);
        chat_keyboard_notify(streq(operation, "up") ? UI_KEYBOARD_UP : UI_KEYBOARD_DOWN);
        return;
    }
    if (streq(operation, "delete")) {
        unsigned now = chat_keyboard_time();
        u32 hold = 0;
        keyboard_input_sample(&hold, nullptr);
        int held = (hold & KEYBOARD_PAD_B) || (k->touching && k->held_id == KEYBOARD_KEY_BACKSPACE) ||
                   ((hold & KEYBOARD_PAD_A) && k->focused >= 0 && k->buttons[k->focused] &&
                    ui_button_id(k->buttons[k->focused]) == KEYBOARD_KEY_BACKSPACE);
        if (held && k->delete_active && static_cast<int>(now - k->delete_deadline) < 0) {
            return;
        }
        k->delete_deadline = now + (held && k->delete_active ? 80 : 400);
        k->delete_active = static_cast<unsigned>(held);
        keyboard_sound_play_key(k->screen.object);
    }
    if (k->converting) {
        k->candidates_dirty = 1;
        if (streq(operation, "cancel") || streq(operation, "delete")) {
            ime_cancel(chat_keyboard_ime());
            k->converting = 0;
            return;
        }
        if (streq(operation, "left") || streq(operation, "right")) {
            int count = static_cast<int>(ime_segment_count(chat_keyboard_ime()));
            int next = ime_segment_active(chat_keyboard_ime()) + (streq(operation, "left") ? -1 : 1);
            if (count) {
                ime_segment_focus(chat_keyboard_ime(), static_cast<unsigned>((next + count) % count));
            }
            return;
        }
        if (streq(operation, "up") || streq(operation, "down")) {
            ime_bar_move(chat_keyboard_ime(), streq(operation, "up") ? -1 : 1);
            return;
        }
        chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
        if (streq(operation, "enter")) {
            return;
        }
    }
    e->tab_enabled = (k->flags & 1) && e->length && e->text[0] == '/';
    unsigned previous_caret = e->cursor;
    unsigned previous_generation = e->generation;
    keyboard_editor_apply(e, operation, text ? text : "", id, chat_keyboard_time());
    if (!e->error && e->generation != previous_generation && e->cursor > previous_caret &&
        (streq(operation, "space") || streq(operation, "insert"))) {
        unsigned inserted = e->text[previous_caret];
        if (!ime_word_letter(inserted) && inserted != '\'' && inserted != 0x2019 && inserted != '-') {
            chat_keyboard_learn_word(previous_caret);
        }
    }
    if (e->error) {
        return;
    }
    if (e->action == KEYBOARD_EDITOR_SUBMIT) {
        close_keyboard(1);
        return;
    }
    if (e->action == KEYBOARD_EDITOR_CANCEL) {
        close_keyboard(0);
        return;
    }
    if (e->action == KEYBOARD_EDITOR_TAB) {
        chat_keyboard_notify(UI_KEYBOARD_TAB);
        return;
    }
    if (e->action == KEYBOARD_EDITOR_COMMAND) {
        chat_keyboard_notify(UI_KEYBOARD_COMMAND);
        return;
    }
    if (k->caps == 1 && (streq(operation, "insert") || streq(operation, "romaji-hira") ||
                         streq(operation, "romaji-kata") || streq(operation, "space"))) {
        k->caps = 0;
        k->layout_generation++;
    }
    if (e->changed || streq(operation, "left") || streq(operation, "right") || streq(operation, "up") ||
        streq(operation, "down")) {
        k->query_generation = ~e->generation;
        chat_keyboard_notify(UI_KEYBOARD_CHANGED);
    }
}
static void setup(void *screen) {
    static const char *names[] = {"button.menu_up",
                                  "button.menu_down",
                                  "button.menu_left",
                                  "button.menu_right",
                                  "button.menu_ok",
                                  "button.controller_select",
                                  "button.menu_cancel",
                                  "button.pause",
                                  "button.inventory_left",
                                  "button.inventory_right",
                                  "button.menu_tab_left",
                                  "button.menu_tab_right",
                                  "button.controller_secondary_select",
                                  "button.menu_clear"};
    chat_keyboard->screen.object = screen;
    chat_keyboard->state.keyboard_screen = screen;
    for (unsigned i = 0; i < 14; i++) {
        chat_keyboard->bindings[i] = ui_input_binding(screen, names[i]);
    }
    chat_keyboard_layout(screen);
}
static void closed(void *screen) {
    if (!chat_keyboard || chat_keyboard->screen.object != screen) {
        return;
    }
    chat_keyboard->state.active = chat_keyboard->state.keyboard_closing = 0;
    chat_keyboard_learning_save();
    keyboard_dictionary_close(chat_keyboard_ime());
}
static int back(void *screen, int) {
    if (!chat_keyboard || chat_keyboard->screen.object != screen) {
        return 0;
    }
    if (chat_keyboard->language_menu) {
        chat_keyboard->language_menu = 0;
        return 1;
    }
    chat_keyboard_action("delete", "", KEYBOARD_KEY_BACKSPACE);
    return 1;
}
static void press(void *screen, void *button) {
    if (!chat_keyboard || chat_keyboard->screen.object != screen) {
        return;
    }
    if (button) {
        chat_keyboard_key(ui_button_id(button));
    }
}
static void next(void *screen) {
    chat_keyboard_navigate(screen, 0, 4);
}
static void previous(void *screen) {
    chat_keyboard_navigate(screen, 0, 3);
}
static void mapped_release(void *screen, int binding, int) {
    ChatKeyboard *k = chat_keyboard;
    if (k && k->screen.object == screen && (binding == k->bindings[4] || binding == k->bindings[5])) {
        int release_key = k->controller_release_key;
        k->controller_confirm = 0;
        k->controller_release_key = 0;
        if (release_key && !chat_keyboard->state.keyboard_closing && k->focused >= 0 && k->buttons[k->focused] &&
            ui_button_id(k->buttons[k->focused]) == release_key) {
            chat_keyboard_key(release_key);
        }
    }
}
static void mapped(void *screen, int binding, int event) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || k->screen.object != screen || chat_keyboard->state.keyboard_closing) {
        return;
    }
    u32 hold = 0;
    keyboard_input_sample(&hold, nullptr);
    k->activation_hold &= hold;
    if (k->activation_hold || binding < 0) {
        return;
    }
    unsigned terminal = hold & (KEYBOARD_PAD_START | KEYBOARD_PAD_SELECT);
    if (terminal) {
        k->terminal_hold |= terminal;
        return;
    }
    if (k->terminal_hold) {
        return;
    }
    if (binding == k->bindings[4] || binding == k->bindings[5]) {
        if (k->controller_confirm) {
            return;
        }
        k->controller_confirm = 1;
    }
    if (k->converting) {
        k->candidates_dirty = 1;
        for (unsigned i = 0; i < 4; i++) {
            if (binding == k->bindings[i]) {
                chat_keyboard_navigate(screen, 0, static_cast<int>(i) + 1);
                return;
            }
        }
        if (binding == k->bindings[4]) {
            keyboard_sound_play_key(screen);
            chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
            return;
        }
    }
    if ((hold & KEYBOARD_PAD_L) && (binding == k->bindings[12] || binding == k->bindings[13]) &&
        (k->flags & UI_KEYBOARD_CHAT) && (k->flags & UI_KEYBOARD_ALLOW_COMMAND)) {
        chat_keyboard_notify(UI_KEYBOARD_COMMAND);
        return;
    }
    for (unsigned i = 0; i < 4; i++) {
        if (binding == k->bindings[i]) {
            chat_keyboard_navigate(screen, 0, static_cast<int>(i) + 1);
            return;
        }
    }
    if (binding == k->bindings[4] || binding == k->bindings[5]) {
        if (k->language_menu) {
            keyboard_sound_play_key(k->screen.object);
            chat_keyboard_select_language(k->language_menu - 1);
            return;
        }
        if (k->focused == CHAT_FOCUS_IME_BAR) {
            keyboard_sound_play_key(screen);
            chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 0);
            return;
        }
        if (k->focused >= 0 && k->buttons[k->focused]) {
            int id = ui_button_id(k->buttons[k->focused]);
            /* keys that close the keyboard or notify its owner run on release, as touch does, screens such as
               quick commands act on release, so a press-time action hands them this button's release */
            if (id == KEYBOARD_KEY_SUBMIT || id == KEYBOARD_KEY_CANCEL || id == KEYBOARD_KEY_COMMAND ||
                id == KEYBOARD_KEY_TAB || (id == KEYBOARD_KEY_ENTER && k->editor.enter_submits)) {
                k->controller_release_key = id;
            } else {
                chat_keyboard_key(id);
            }
        }
    } else if (binding == k->bindings[6]) {
        back(screen, 0);
    } else if (binding == k->bindings[7]) {
        keyboard_sound_play_key(screen);
        close_keyboard(1);
    } else if (binding == k->bindings[8]) {
        if (!(k->flags & UI_KEYBOARD_CHAT)) {
            chat_keyboard_notify(UI_KEYBOARD_PAGE_PREV);
        }
    } else if (binding == k->bindings[9]) {
        if (!(k->flags & UI_KEYBOARD_CHAT)) {
            chat_keyboard_notify(UI_KEYBOARD_PAGE_NEXT);
        }
    } else if (binding == k->bindings[10]) {
        if (!(k->flags & UI_KEYBOARD_CHAT)) {
            chat_keyboard_action("left", "", KEYBOARD_KEY_LEFT);
        }
    } else if (binding == k->bindings[11]) {
        if (!(k->flags & UI_KEYBOARD_CHAT)) {
            chat_keyboard_action("right", "", KEYBOARD_KEY_RIGHT);
        }
    } else if (binding == k->bindings[12]) {
        chat_keyboard_key(KEYBOARD_KEY_SHIFT);
    } else if (binding == k->bindings[13]) {
        k->page = k->page ? 0 : 1;
        k->caps = 0;
        k->layout_generation++;
    } else {
        (reinterpret_cast<void (*)(void *, int, int)>(SEAM_Screen_handleMappedButton))(screen, binding, event);
    }
}

static void chat_shoulders(ChatKeyboard *keyboard, u32 trigger) {
    const bool old = console_is_old3ds();
    const u32 page_previous = old ? KEYBOARD_PAD_L : KEYBOARD_PAD_ZL;
    const u32 page_next = old ? KEYBOARD_PAD_R : KEYBOARD_PAD_ZR;
    if (trigger & (page_previous | page_next)) {
        chat_keyboard_notify(trigger & page_previous ? UI_KEYBOARD_PAGE_PREV : UI_KEYBOARD_PAGE_NEXT);
        return;
    }
    if (old || !(trigger & (KEYBOARD_PAD_L | KEYBOARD_PAD_R))) {
        return;
    }
    if (keyboard->converting) {
        chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
    }
    if (!keyboard->converting) {
        keyboard_editor_commit(&keyboard->editor);
        if (!keyboard->editor.error) {
            chat_keyboard_notify(trigger & KEYBOARD_PAD_L ? UI_KEYBOARD_UP : UI_KEYBOARD_DOWN);
        }
    }
}

static void render(void *screen, int x, int y, int mask, float) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || k->screen.object != screen) {
        return;
    }
    if (mask & UI_SCREEN_TOP) {
        chat_keyboard_notify(UI_KEYBOARD_DRAW);
    }
    if (mask & UI_SCREEN_BOTTOM) {
        u32 hold = 0;
        u32 trigger = 0;
        keyboard_input_sample(&hold, &trigger);
        k->activation_hold &= hold;
        trigger &= ~k->activation_hold;
        if (!k->state.keyboard_closing && (k->flags & UI_KEYBOARD_CHAT) &&
            (trigger & (KEYBOARD_PAD_L | KEYBOARD_PAD_R | KEYBOARD_PAD_ZL | KEYBOARD_PAD_ZR))) {
            chat_shoulders(k, trigger);
        }
        if (!chat_keyboard->state.keyboard_closing) {
            k->terminal_hold |= trigger & (KEYBOARD_PAD_START | KEYBOARD_PAD_SELECT);
        }
        unsigned repeat =
            hold & (KEYBOARD_PAD_LEFT | KEYBOARD_PAD_RIGHT | KEYBOARD_PAD_UP | KEYBOARD_PAD_DOWN | KEYBOARD_PAD_B);
        if (repeat != k->controller_repeat) {
            k->controller_repeat = repeat;
            k->controller_deadline = chat_keyboard_time() + 400;
        } else if (repeat && static_cast<int>(chat_keyboard_time() - k->controller_deadline) >= 0) {
            k->controller_deadline = chat_keyboard_time() + 80;
            if (repeat & KEYBOARD_PAD_B) {
                chat_keyboard_action("delete", "", KEYBOARD_KEY_BACKSPACE);
            } else {
                chat_keyboard_navigate(screen, 0,
                                       repeat & KEYBOARD_PAD_UP     ? 1
                                       : repeat & KEYBOARD_PAD_DOWN ? 2
                                       : repeat & KEYBOARD_PAD_LEFT ? 3
                                                                    : 4);
            }
        }
        if (!(hold & (KEYBOARD_PAD_A | KEYBOARD_PAD_B)) && !(k->touching && k->held_id == KEYBOARD_KEY_BACKSPACE)) {
            k->delete_active = 0;
        }
        if (!chat_keyboard->state.keyboard_closing) {
            chat_keyboard_touch_update(x, y);
            chat_keyboard_render_bottom(screen, x, y);
            if (k->terminal_hold && !(hold & (KEYBOARD_PAD_START | KEYBOARD_PAD_SELECT))) {
                int submit = !(k->terminal_hold & KEYBOARD_PAD_SELECT);
                k->terminal_hold = 0;
                keyboard_sound_play_key(screen);
                close_keyboard(submit);
            }
        }
    }
}
void chat_keyboard_release_resources() {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    ui_text_entry_view_reset();
    keyboard_label_mesh_reset();
    keyboard_font_reset();
    ui_mesh_cache_reset(&k->background);
    ui_mesh_cache_reset(&k->focus_background);
    for (unsigned i = 0; i < 10; i++) {
        ui_sprite_destroy(k->sprites[i]);
        k->sprites[i] = nullptr;
    }
    k->font = nullptr;
    k->drawn_generation = ~k->layout_generation;
}
void chat_keyboard_invalidate() {
    chat_keyboard_release_resources();
}
void chat_keyboard_reset() {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    chat_keyboard_learning_save();
    keyboard_dictionary_close(chat_keyboard_ime());
    chat_keyboard_release_resources();
    ui_shared_release(&k->screen);
    if (chat_keyboard->state.text) {
        ui_heap_free(chat_keyboard->state.text);
        chat_keyboard->state.text = nullptr;
    }
    chat_keyboard->state.keyboard_screen = chat_keyboard->state.keyboard_control = nullptr;
    chat_keyboard->state.active = chat_keyboard->state.keyboard_closing = 0;
    std::destroy_at(k);
    ui_heap_free(k);
    chat_keyboard = nullptr;
}
int chat_keyboard_open(void *owner, const char *initial, unsigned limit, unsigned flags, UiKeyboardAction callback) {
    static const UiCustomScreenHooks hooks = {.setup = setup,
                                              .render = render,
                                              .press = press,
                                              .on_back = back,
                                              .closed = closed,
                                              .mapped = mapped_release,
                                              .move = chat_keyboard_navigate,
                                              .next = next,
                                              .previous = previous,
                                              .touch_down = chat_keyboard_touch_down,
                                              .touch_release = chat_keyboard_touch_release,
                                              .mapped_down = mapped};
    if (!chat_keyboard_ime()) {
        return 0;
    }
    ime_set_language(chat_keyboard_ime(), IME_ENGLISH);
    ime_context_reset(chat_keyboard_ime());
    ime_query(chat_keyboard_ime(), "", 0, 0);
    unsigned byte_limit = flags & UI_KEYBOARD_CHARACTER_LIMIT ? limit * 4 : limit;
    unsigned glyph_capacity =
        (byte_limit < static_cast<int>(KEYBOARD_EDITOR_CAPACITY) ? byte_limit
                                                                 : static_cast<int>(KEYBOARD_EDITOR_CAPACITY)) +
        1;
    unsigned storage_size = glyph_capacity * (sizeof(KeyboardTextPosition) + sizeof(unsigned) + sizeof(int)) +
                            byte_limit * 2 + IME_UTF8_CAPACITY + 1;
    ChatKeyboard *k = static_cast<ChatKeyboard *>(ui_heap_alloc(sizeof(*k) + storage_size));
    if (!k) {
        return 0;
    }
    std::construct_at(k);
    k->glyph_capacity = glyph_capacity;
    k->positions = reinterpret_cast<KeyboardTextPosition *>(k + 1);
    k->codepoints = reinterpret_cast<unsigned *>(k->positions + glyph_capacity);
    k->widths = reinterpret_cast<int *>(k->codepoints + glyph_capacity);
    k->context_prefix = reinterpret_cast<char *>(k->widths + glyph_capacity);
    k->preview = k->context_prefix + byte_limit + 1;
    chat_keyboard = k;
    k->vtable = screen_vtable;
    k->owner = owner;
    k->callback = callback;
    k->flags = flags;
    char locale[32] = {};
    current_language_code(locale, sizeof(locale));
    k->language_options = keyboard_languages_for_locale(locale);
    k->language = keyboard_language_for_locale(locale);
    if (!keyboard_dictionary_installed(k->language)) {
        k->language =
            (k->language_options & (1u << KEYBOARD_LANGUAGE_EN_GB)) ? KEYBOARD_LANGUAGE_EN_GB : KEYBOARD_LANGUAGE_EN_US;
    }
    k->page = keyboard_language_first_page(k->language);
    k->focused = 0;
    k->held_id = CHAT_HOLD_NONE;
    k->context_end = ~0u;
    keyboard_editor_reset(&k->editor, byte_limit, (flags & UI_KEYBOARD_ENTER_SUBMITS) != 0);
    if (flags & UI_KEYBOARD_CHARACTER_LIMIT) {
        k->editor.character_limit = limit;
    }
    keyboard_editor_import(&k->editor, initial);
    k->initial_generation = k->editor.generation;
    k->blink_start = chat_keyboard_time();
    k->query_generation = ~k->editor.generation;
    k->layout_generation = 1;
    chat_keyboard->state.text = static_cast<char *>(ui_heap_alloc(byte_limit + 1));
    if (!chat_keyboard->state.text) {
        chat_keyboard_reset();
        return 0;
    }
    chat_keyboard->state.input_limit = byte_limit;
    chat_keyboard_sync();
    keyboard_input_sample(&k->activation_hold, nullptr);
    keyboard_textbox_view_reset(&k->view);
    keyboard_text_touch_reset(&k->touch);
    if (!(flags & UI_KEYBOARD_DICTIONARY_OFF)) {
        chat_keyboard_learning_load();
        keyboard_dictionary_prepare(chat_keyboard_ime(), k->language);
        ime_set_language(chat_keyboard_ime(), chat_keyboard_ime_language());
    }
    if (!ui_custom_screen_push(ui_screen_game(owner), ui_screen_client(owner), &k->vtable, &hooks, &k->screen)) {
        screen_vtable = k->vtable;
        chat_keyboard_reset();
        return 0;
    }
    screen_vtable = k->vtable;
    chat_keyboard->state.keyboard_screen = k->screen.object;
    chat_keyboard->state.keyboard_control = k->screen.control;
    chat_keyboard->state.active = 1;
    return 1;
}

void chat_keyboard_refresh() {
    ChatKeyboard *k = chat_keyboard;
    if (!k) {
        return;
    }
    for (unsigned i = 0; i < CHAT_KEYS + CHAT_EXTRA; i++) {
        if (k->buttons[i]) {
            ui_button_set_background_resource(k->buttons[i], "textures/gui/spritesheet", 1);
        }
    }
    chat_keyboard_invalidate();
}
