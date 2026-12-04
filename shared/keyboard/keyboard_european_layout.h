#ifndef NUMC3DS_KEYBOARD_EUROPEAN_LAYOUT_H
#define NUMC3DS_KEYBOARD_EUROPEAN_LAYOUT_H

#include "keyboard_page_layout.h"
#include "keyboard_languages.h"

static UiKeyboardKeyLayout keyboard_european_key(unsigned index, unsigned page, unsigned caps, unsigned language) {
    int cyrillic = language == KEYBOARD_LANGUAGE_RUSSIAN && page == KEYBOARD_PAGE_CYRILLIC;
    UiKeyboardKeyLayout key = keyboard_english_key(index, cyrillic ? 0 : page, caps);
    if (page >= 10 && !cyrillic) {
        key.id = -1;
        return key;
    }
    if (index < UI_KEYBOARD_MAIN_KEY_COUNT && (!page || cyrillic)) {
        key.label = keyboard_language_letter(language, index, caps, cyrillic);
    }
    if (index == UI_KEYBOARD_LANGUAGE_INDEX) {
        key.label = keyboard_language_caption(language, KEYBOARD_CAPTION_LANGUAGE);
    }
    if (index == 80 && page > 0 && page < 10) {
        key = (UiKeyboardKeyLayout){
            KEYBOARD_KEY_LANGUAGE, 101, 11, 89, 29, keyboard_language_caption(language, KEYBOARD_CAPTION_LANGUAGE)};
    }
    if (index >= 59 && index <= 61) {
        key.label = keyboard_language_caption(
            language, static_cast<KeyboardLanguageCaption>(KEYBOARD_CAPTION_ALPHABET + index - 59));
    }
    if (language == KEYBOARD_LANGUAGE_RUSSIAN) {
        if (index >= 59 && index <= 61) {
            key.x = 49 + static_cast<int>(index - 59) * 56;
            key.width = 56;
        }
        if (index == 78) {
            key = (UiKeyboardKeyLayout){KEYBOARD_KEY_CYRILLIC,
                                        217,
                                        192,
                                        56,
                                        22,
                                        keyboard_language_caption(language, KEYBOARD_CAPTION_CYRILLIC)};
        }
    }
    return key;
}

#endif
