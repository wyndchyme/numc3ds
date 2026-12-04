#include "chat_keyboard_internal.h"
#include "../../../../shared/keyboard/keyboard_scene.h"
#include "keyboard_dictionary.h"

unsigned chat_keyboard_ime_language() {
    static const unsigned languages[KEYBOARD_LANGUAGE_COUNT] = {
        IME_ENGLISH, IME_JAPANESE,   IME_ENGLISH, IME_FRENCH, IME_GERMAN,  IME_ITALIAN,   IME_SPANISH,
        IME_DUTCH,   IME_PORTUGUESE, IME_RUSSIAN, IME_FRENCH, IME_SPANISH, IME_PORTUGUESE};
    return chat_keyboard && chat_keyboard->language < static_cast<int>(KEYBOARD_LANGUAGE_COUNT)
               ? languages[chat_keyboard->language]
               : static_cast<int>(IME_ENGLISH);
}

int chat_keyboard_dictionary_enabled() {
    return chat_keyboard && !(chat_keyboard->flags & UI_KEYBOARD_DICTIONARY_OFF);
}

void chat_keyboard_select_language(unsigned language) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || language >= KEYBOARD_LANGUAGE_COUNT || !keyboard_dictionary_installed(language) ||
        !(k->language_options & (1u << language))) {
        return;
    }
    if (k->converting) {
        chat_keyboard_pick(ime_bar_selected(chat_keyboard_ime()), 1);
        if (k->converting) {
            return;
        }
    }
    keyboard_editor_commit(&k->editor);
    if (k->editor.error) {
        return;
    }
    if (!(k->flags & UI_KEYBOARD_DICTIONARY_OFF) && !keyboard_dictionary_prepare(chat_keyboard_ime(), language)) {
        keyboard_dictionary_prepare(chat_keyboard_ime(), k->language);
        return;
    }
    k->language = language;
    ime_set_language(chat_keyboard_ime(), chat_keyboard_ime_language());
    k->page = keyboard_language_first_page(language);
    k->caps = 0;
    k->language_menu = 0;
    k->touch.menu = 0;
    k->layout_generation++;
    k->query_generation = ~k->editor.generation;
    k->candidates_dirty = 1;
    k->context_end = ~0u;
    ime_context_reset(chat_keyboard_ime());
    ime_query(chat_keyboard_ime(), "", 0, 0);
    chat_keyboard_sync();
}

static unsigned installed_languages(unsigned *languages) {
    unsigned count = 0;
    for (unsigned language = 0; language < KEYBOARD_LANGUAGE_COUNT; language++) {
        if (keyboard_dictionary_installed(language) && (chat_keyboard->language_options & (1u << language))) {
            languages[count++] = language;
        }
    }
    return count;
}

void chat_keyboard_language_navigate(int direction) {
    ChatKeyboard *k = chat_keyboard;
    unsigned languages[KEYBOARD_LANGUAGE_COUNT];
    unsigned count = installed_languages(languages);
    unsigned index = 0;
    while (index < count && languages[index] + 1 != static_cast<unsigned>(k->language_menu)) {
        index++;
    }
    if (index == count) {
        return;
    }
    int next = index;
    if (direction == 1) {
        next -= KEYBOARD_LANGUAGE_MENU_COLUMNS;
    } else if (direction == 2) {
        next += KEYBOARD_LANGUAGE_MENU_COLUMNS;
    } else if (direction == 3 && index % KEYBOARD_LANGUAGE_MENU_COLUMNS) {
        next--;
    } else if (direction == 4 && index % KEYBOARD_LANGUAGE_MENU_COLUMNS + 1 < KEYBOARD_LANGUAGE_MENU_COLUMNS) {
        next++;
    }
    if (next >= 0 && static_cast<unsigned>(next) < count) {
        k->language_menu = languages[next] + 1;
    }
}

void chat_keyboard_language_draw(void *screen, void (*button)(void *, unsigned, int, int, int, int, const char *)) {
    ChatKeyboard *k = chat_keyboard;
    unsigned languages[KEYBOARD_LANGUAGE_COUNT];
    unsigned count = installed_languages(languages);
    UiKeyboardKeyLayout menu =
        keyboard_scene_language_menu(k->page, k->caps, chat_keyboard_layout_flags(), k->language, count);
    for (unsigned index = 0; index < count; index++) {
        int x = menu.x + (index % KEYBOARD_LANGUAGE_MENU_COLUMNS) * KEYBOARD_LANGUAGE_MENU_ITEM_WIDTH;
        int y = menu.y + (index / KEYBOARD_LANGUAGE_MENU_COLUMNS) * KEYBOARD_LANGUAGE_MENU_ITEM_HEIGHT;
        unsigned language = languages[index];
        button(screen, KEYBOARD_LANGUAGE_MENU_FIRST_BUTTON + language, x, y, KEYBOARD_LANGUAGE_MENU_ITEM_WIDTH + 2,
               KEYBOARD_LANGUAGE_MENU_ITEM_HEIGHT + 2, keyboard_language_name(language));
    }
    if (k->language_menu && keyboard_dictionary_installed(k->language_menu - 1)) {
        ui_button_draw_highlight(
            screen, k->buttons[static_cast<int>(CHAT_KEYS) + static_cast<int>(KEYBOARD_LANGUAGE_MENU_FIRST_BUTTON) +
                               k->language_menu - 1]);
    }
}

int chat_keyboard_language_hit(int x, int y) {
    ChatKeyboard *k = chat_keyboard;
    unsigned languages[KEYBOARD_LANGUAGE_COUNT];
    unsigned count = installed_languages(languages);
    UiKeyboardKeyLayout menu =
        keyboard_scene_language_menu(k->page, k->caps, chat_keyboard_layout_flags(), k->language, count);
    x -= menu.x;
    y -= menu.y;
    if (x < 0 || y < 0 || x >= menu.width || y >= menu.height) {
        return -1;
    }
    unsigned index = static_cast<unsigned>(y) / KEYBOARD_LANGUAGE_MENU_ITEM_HEIGHT;
    return index < count ? static_cast<int>(languages[index]) : -1;
}
