#ifndef NUMC3DS_KEYBOARD_INPUT_ACTIONS_H
#define NUMC3DS_KEYBOARD_INPUT_ACTIONS_H
#include "keyboard_key_ids.h"
#include "keyboard_languages.h"
static int keyboard_action_insert(const char *operation) {
    return operation[0] == 'i';
}

static void keyboard_each_input(unsigned page, unsigned caps, unsigned flags, unsigned language,
                                void (*visit)(void *, int, const char *, const char *), void *context) {
    for (unsigned int i = 0; i < UI_KEYBOARD_MAIN_KEY_COUNT + UI_KEYBOARD_CONTROL_COUNT; i++) {
        UiKeyboardKeyLayout key = keyboard_layout_key(i, page, caps, language, flags);
        const char *operation = nullptr;
        const char *text = key.label;
        if (!keyboard_scene_key_visible(i, page, caps, flags, language)) {
            continue;
        }
        if (page == 12 || page == 13) {
            if (key.id >= 400 && key.id < 450) {
                operation = "kana";
            }
            if (key.id == KEYBOARD_KEY_DAKUTEN) {
                operation = "dakuten";
            }
            if (key.id == KEYBOARD_KEY_HANDAKUTEN) {
                operation = "handakuten";
            }
            if (key.id == KEYBOARD_KEY_SMALL_KANA) {
                operation = "small";
            }
        } else if (i < 45 && (!page || page == 18 || page == 19 || page == KEYBOARD_PAGE_CYRILLIC || i < 36)) {
            operation = "insert";
            if (page == 18) {
                operation = "romaji-hira";
            } else if (page == 19) {
                operation = "romaji-kata";
            }
        }
        if (key.id == KEYBOARD_KEY_BACKSPACE) {
            operation = "delete";
        }
        if (key.id == KEYBOARD_KEY_SPACE) {
            operation = "space";
            text = " ";
        }
        if (key.id == KEYBOARD_KEY_ENTER) {
            operation = "enter";
        }
        if (key.id == KEYBOARD_KEY_SUBMIT) {
            operation = "submit";
        }
        if (key.id == KEYBOARD_KEY_CANCEL) {
            operation = "cancel";
        }
        if (key.id == KEYBOARD_KEY_TAB) {
            operation = "tab";
        }
        if (key.id == KEYBOARD_KEY_COMMAND) {
            operation = "command";
        }
        if (key.id == KEYBOARD_KEY_LEFT) {
            operation = "left";
        }
        if (key.id == KEYBOARD_KEY_RIGHT) {
            operation = "right";
        }
        if (key.id == KEYBOARD_KEY_UP) {
            operation = "up";
        }
        if (key.id == KEYBOARD_KEY_DOWN) {
            operation = "down";
        }
        if (operation && keyboard_action_insert(operation) && (!text[0] || (text[0] == ' ' && !text[1]))) {
            operation = nullptr;
        }
        if (operation) {
            visit(context, key.id, operation, text);
        }
    }
}

#endif
