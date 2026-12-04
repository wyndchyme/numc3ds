#ifndef NUMC3DS_KEYBOARD_PAGE_LAYOUT_H
#define NUMC3DS_KEYBOARD_PAGE_LAYOUT_H
#include "keyboard_key_ids.h"

#include "keyboard_layout.h"

static unsigned keyboard_layout_page_first(unsigned page) {
    return page < UI_KEYBOARD_SYMBOL_BEGIN ? UI_KEYBOARD_MORE_BEGIN : UI_KEYBOARD_SYMBOL_BEGIN;
}

static unsigned keyboard_layout_page_total(unsigned page) {
    return page < UI_KEYBOARD_SYMBOL_BEGIN ? 6 : 3;
}

static UiKeyboardKeyLayout keyboard_english_key(unsigned index, unsigned page, unsigned caps) {
    UiKeyboardKeyLayout key = keyboard_key_layout[index];
    if (index >= 66) {
        key.id = -1;
        return key;
    }
    if (page >= UI_KEYBOARD_SYMBOL_BEGIN + 3) {
        page = 0;
    }
    unsigned int grid = page && page < UI_KEYBOARD_SYMBOL_BEGIN + 3;
    if (index < UI_KEYBOARD_MAIN_KEY_COUNT) {
        if (!page) {
            key.label = caps == 1   ? keyboard_us_shift[index]
                        : caps == 2 ? keyboard_us_caps[index]
                                    : keyboard_us_letters[index];
        } else if (grid && index < 36) {
            key.id = 200 + static_cast<int>(index);
            key.x = 34 + static_cast<int>(index % 9) * 24;
            key.y = 71 + static_cast<int>(index / 9) * 22;
            key.width = 24;
            key.height = 22;
            key.label = page < UI_KEYBOARD_SYMBOL_BEGIN
                            ? (caps ? keyboard_us_more_caps[page - 1][index] : keyboard_us_more[page - 1][index])
                            : keyboard_us_symbols[page - UI_KEYBOARD_SYMBOL_BEGIN][index];
        } else {
            key.id = -1;
        }
        return key;
    }
    if (grid) {
        if (index == UI_KEYBOARD_DELETE_INDEX) {
            key.x = 250;
            key.width = 38;
        }
        /* Align the opaque Minecraft borders along the grid control column */
        if (index == 46) {
            key.x = 250;
            key.width = 38;
            key.height = 66;
            key.label = "↵";
        }
        if (index == UI_KEYBOARD_CAPS_INDEX) {
            key.x = 34;
            key.width = 56;
            key.label = "";
        }
        if (index == 49) {
            key.x = 89;
            key.width = 144;
        }
        if (index == UI_KEYBOARD_SHIFT_INDEX || index == UI_KEYBOARD_LANGUAGE_INDEX) {
            key.id = -1;
        }
        if (index == UI_KEYBOARD_PAGE_INDEX) {
            static const char *const counters6[] = {"1/6", "2/6", "3/6", "4/6", "5/6", "6/6"};
            static const char *const counters3[] = {"1/3", "2/3", "3/3"};
            key.label = page < UI_KEYBOARD_SYMBOL_BEGIN ? counters6[page - 1] : counters3[page - 7];
        }
        if (index == UI_KEYBOARD_PAGE_LEFT_INDEX && page == keyboard_layout_page_first(page)) {
            key.id = -1;
        }
        if (index == UI_KEYBOARD_PAGE_RIGHT_INDEX &&
            page + 1 == keyboard_layout_page_first(page) + keyboard_layout_page_total(page)) {
            key.id = -1;
        }
    } else if (index >= UI_KEYBOARD_PAGE_INDEX) {
        key.id = -1;
    }
    return key;
}

#endif
