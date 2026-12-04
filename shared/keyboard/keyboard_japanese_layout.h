#ifndef NUMC3DS_KEYBOARD_JAPANESE_LAYOUT_H
#define NUMC3DS_KEYBOARD_JAPANESE_LAYOUT_H
#include "keyboard_key_ids.h"

#include "keyboard_page_layout.h"
#include "keyboard_layout_flags.h"
#include "keyboard_japanese_pages.h"
#include "keyboard_european_layout.h"

static UiKeyboardKeyLayout keyboard_layout_key_unpositioned(unsigned index, unsigned page, unsigned caps,
                                                            unsigned language) {
    unsigned japanese = keyboard_language_is_japanese(language);
    if (language >= KEYBOARD_LANGUAGE_EN_GB && language < KEYBOARD_LANGUAGE_COUNT) {
        return keyboard_european_key(index, page, caps, language);
    }
    unsigned kana = page == 12 || page == 13;
    unsigned roman = !page || page == 18 || page == 19;
    UiKeyboardKeyLayout key = keyboard_english_key(index, page < 12 ? page : 0, caps);
    if (!japanese) {
        if (page >= 12) {
            key.id = -1;
        }
        if (index == 80 && page > 0 && page < 10) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_LANGUAGE, 101, 11, 89, 29, "English"};
        }
        return key;
    }
    if (kana) {
        unsigned character;
        if (index < 45) {
            character = index;
        } else {
            if (index >= 66 && index <= 70) {
                character = index - 21;
            } else {
                character = 50;
            }
        }
        key.id = -1;
        if (character < 50) {
            const char *const *labels = page == 12 ? (caps ? keyboard_jp_hiragana_small : keyboard_jp_hiragana)
                                                   : (caps ? keyboard_jp_katakana_small : keyboard_jp_katakana);
            key = (UiKeyboardKeyLayout){400 + static_cast<int>(character),
                                        40 + static_cast<int>(character % 10) * 24,
                                        71 + static_cast<int>(character / 10) * 22,
                                        24,
                                        22,
                                        labels[character]};
        } else if (index == 45) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_BACKSPACE, 280, 71, 38, 22, "消去"};
        } else if (index == 46) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_ENTER, 280, 93, 38, 44, "↵"};
        } else if (index == 49) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_SPACE, 280, 159, 38, 22, "空白"};
        } else if (index >= 71 && index <= 75) {
            static const char *const labels[] = {"゛", "゜", "小字", "かな", "カナ"};
            key = (UiKeyboardKeyLayout){94 + static_cast<int>(index - 71),
                                        3,
                                        71 + static_cast<int>(index - 71) * 22,
                                        38,
                                        22,
                                        labels[index - 71]};
        } else if (index == 76) {
            key = (UiKeyboardKeyLayout){99, 280, 137, 38, 22, "ー"};
        } else if (index == 50 || (index >= 51 && index <= 57) || (index >= 59 && index <= 61)) {
            key = keyboard_key_layout[index];
        }
    } else if (roman) {
        if (index < 45) {
            key.label = page        ? (caps ? keyboard_jp_romaji_caps[index] : keyboard_jp_romaji[index])
                        : caps == 1 ? keyboard_jp_shift[index]
                        : caps == 2 ? keyboard_jp_caps[index]
                                    : keyboard_jp_letters[index];
        }
        if (index == UI_KEYBOARD_LANGUAGE_INDEX) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_LANGUAGE, 265, 159, 52, 22, "日本語"};
        }
        if (index == 77) {
            key = (UiKeyboardKeyLayout){
                KEYBOARD_KEY_ROMAJI_MODE, 213, 159, 52, 22, page == 18 ? "かな" : page == 19 ? "カナ" : "英数"};
        }
        if (index == 78 || index == 79) {
            key.id = -1;
        }
    } else if (page >= 7 && page <= 9 && index < 36) {
        key.label = keyboard_jp_symbols[page - 7][index];
    }
    if (index >= 59 && index <= 61) {
        static const char *const tabs[] = {"ABC", "あいう", "記号"};
        key.label = tabs[index - 59];
    }
    if (index == 80) {
        key = (UiKeyboardKeyLayout){roman ? -1 : 74, 101, 11, 89, 29, "日本語"};
    }
    return key;
}

static UiKeyboardKeyLayout keyboard_layout_key(unsigned index, unsigned page, unsigned caps, unsigned language,
                                               unsigned flags) {
    UiKeyboardKeyLayout key = keyboard_layout_key_unpositioned(index, page, caps, language);
    if (index == 62) {
        key.id = -1;
    }
    if (!(flags & KEYBOARD_LAYOUT_NO_DICTIONARY) && key.y >= 71 && key.y < 192) {
        key.y += UI_KEYBOARD_KEY_GROUP_OFFSET_Y;
    }
    return key;
}

#endif
