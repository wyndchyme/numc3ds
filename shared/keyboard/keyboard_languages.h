#ifndef NUMC3DS_KEYBOARD_LANGUAGES_H
#define NUMC3DS_KEYBOARD_LANGUAGES_H

enum KeyboardLanguage {
    KEYBOARD_LANGUAGE_EN_US,
    KEYBOARD_LANGUAGE_JAPANESE,
    KEYBOARD_LANGUAGE_EN_GB,
    KEYBOARD_LANGUAGE_FRENCH,
    KEYBOARD_LANGUAGE_GERMAN,
    KEYBOARD_LANGUAGE_ITALIAN,
    KEYBOARD_LANGUAGE_SPANISH,
    KEYBOARD_LANGUAGE_DUTCH,
    KEYBOARD_LANGUAGE_PORTUGUESE,
    KEYBOARD_LANGUAGE_RUSSIAN,
    KEYBOARD_LANGUAGE_FRENCH_CA,
    KEYBOARD_LANGUAGE_SPANISH_MX,
    KEYBOARD_LANGUAGE_PORTUGUESE_BR,
    KEYBOARD_LANGUAGE_COUNT
};

enum KeyboardLanguageCaption {
    KEYBOARD_CAPTION_LANGUAGE,
    KEYBOARD_CAPTION_ALPHABET,
    KEYBOARD_CAPTION_MORE,
    KEYBOARD_CAPTION_SYMBOL,
    KEYBOARD_CAPTION_CYRILLIC
};

enum {
    KEYBOARD_PAGE_CYRILLIC = 20,
    KEYBOARD_LANGUAGE_MENU_COLUMNS = 1,
    KEYBOARD_REGION_LANGUAGE_LIMIT = 8,
    KEYBOARD_LANGUAGE_MENU_ROWS =
        (KEYBOARD_REGION_LANGUAGE_LIMIT + KEYBOARD_LANGUAGE_MENU_COLUMNS - 1) / KEYBOARD_LANGUAGE_MENU_COLUMNS,
    KEYBOARD_LANGUAGE_MENU_ITEM_WIDTH = 102,
    KEYBOARD_LANGUAGE_MENU_ITEM_HEIGHT = 26,
    KEYBOARD_LANGUAGE_MENU_FIRST_BUTTON = 5
};

const char *keyboard_language_name(unsigned language);
const char *keyboard_language_caption(unsigned language, KeyboardLanguageCaption caption);
const char *keyboard_language_letter(unsigned language, unsigned index, unsigned caps, int cyrillic);
unsigned keyboard_language_for_locale(const char *locale);
unsigned keyboard_language_first_page(unsigned language);
unsigned keyboard_languages_for_locale(const char *locale);

static inline int keyboard_language_is_japanese(unsigned language) {
    return language == KEYBOARD_LANGUAGE_JAPANESE;
}

#endif
