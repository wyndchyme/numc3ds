#include "keyboard_languages.h"

/* European swkbd message tables, in N_Key_00..44 order */
static const char *const english[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "'", "=", "/", "z", "x", "c", "v", "b", "n", "m", ",", ".", "?", "!", "@"},
    {"~", "£", "€", "$", "%", "^", "&", "*",  "(", ")", "_", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "\"", "+", "|", "Z", "X", "C", "V", "B", "N", "M", "<", ">", ";", ":", "#"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "'", "=", "/", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "?", "!", "@"},
};

static const char *const french[3][45] = {
    {"@", "!", "?", "\"", "'", "-", "_", "/", "%", "&", "*", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "q", "s",
     "d", "f", "g", "h",  "j", "k", "l", "m", ";", ":", "w", "x", "c", "v", "b", "n", ",", ".", "´", "`", "^", "¨"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "°", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "Q", "S",
     "D", "F", "G", "H", "J", "K", "L", "M", "(", ")", "W", "X", "C", "V", "B", "N", "€", "$", "´", "`", "^", "¨"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "=", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "Q", "S",
     "D", "F", "G", "H", "J", "K", "L", "M", "×", "÷", "W", "X", "C", "V", "B", "N", "+", "-", "´", "`", "^", "¨"},
};

static const char *const german[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "ß", "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "ü", "ö", "ä", "y", "x", "c", "v", "b", "n", "m", "+", "´", ",", ".", "-"},
    {"!", "\"", "@", "€", "%", "&", "/", "(", ")", "=", "?", "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "A", "S",
     "D", "F",  "G", "H", "J", "K", "L", "Ü", "Ö", "Ä", "Y", "X", "C", "V", "B", "N", "M", "*", "`", ";", ":", "_"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "ß", "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "Ü", "Ö", "Ä", "Y", "X", "C", "V", "B", "N", "M", "*", "`", ";", ":", "_"},
};

static const char *const italian[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "'", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "à", "è", "é", "z", "x", "c", "v", "b", "n", "m", ",", ".", "ì", "ò", "ù"},
    {"!", "\"", "£", "$", "%", "&", "/", "(", ")", "=", "?", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F",  "G", "H", "J", "K", "L", "*", "@", "_", "Z", "X", "C", "V", "B", "N", "M", ";", ":", "€", "+", "-"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "'", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "À", "È", "É", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "Ì", "Ò", "Ù"},
};

static const char *const spanish[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "¡", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "ñ", "´", "¨", "z", "x", "c", "v", "b", "n", "m", "@", ",", ".", "-", "+"},
    {"!", "\"", "$", "%", "&", "/", "(", ")", "=", "?", "¿", "Q", "W", "E",  "R",
     "T", "Y",  "U", "I", "O", "P", "A", "S", "D", "F", "G", "H", "J", "K",  "L",
     "Ñ", "º",  "ª", "Z", "X", "C", "V", "B", "N", "M", "#", ";", ":", "\\", "*"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "¡", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "Ñ", "´", "¨", "Z", "X", "C", "V", "B", "N", "M", "€", ",", ".", "_", "'"},
};

static const char *const dutch[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p",  "a", "s",
     "d", "f", "g", "h", "j", "k", "l", ":", ";", "`", "z", "x", "c", "v", "b", "n", "m", ",", ".", "?", "\"", "'"},
    {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "_", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P",  "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "+", "=", "~", "Z", "X", "C", "V", "B", "N", "M", "<", ">", "/", "\\", "€"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P",  "A", "S",
     "D", "F", "G", "H", "J", "K", "L", ":", ";", "`", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "?", "\"", "'"},
};

static const char *const portuguese[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\\", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "ç", "+", "~", "z",  "x", "c", "v", "b", "n", "m", ",", ".", "-", "=", "º"},
    {"!", "\"", "#", "$", "%", "&", "(", ")", "?", "[", "]", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F",  "G", "H", "J", "K", "L", "Ç", "´", "`", "Z", "X", "C", "V", "B", "N", "M", "€", "{", "}", "<", ">"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "/", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "Ç", "*", "^", "Z", "X", "C", "V", "B", "N", "M", ";", ":", "_", "@", "ª"},
};

static const char *const russian[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "'", "=", "/", "z", "x", "c", "v", "b", "n", "m", ",", ".", "?", "!", "@"},
    {"~", "£", "€", "$", "%", "^", "&", "*",  "(", ")", "_", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "\"", "+", "|", "Z", "X", "C", "V", "B", "N", "M", "<", ">", ";", ":", "#"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "'", "=", "/", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "?", "!", "@"},
};

static const char *const cyrillic[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "ё", "й", "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "ф", "ы",
     "в", "а", "п", "р", "о", "л", "д", "ж", "х", "ъ", "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", "э", ",", "."},
    {"!", "\"", "№", ";", "%", ":", "?", "*", "(", ")", "Ё", "Й", "Ц", "У", "К", "Е", "Н", "Г", "Ш", "Щ", "З", "Ф", "Ы",
     "В", "А",  "П", "Р", "О", "Л", "Д", "Ж", "Х", "Ъ", "Я", "Ч", "С", "М", "И", "Т", "Ь", "Б", "Ю", "Э", "-", "_"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "Ё", "Й", "Ц", "У", "К", "Е", "Н", "Г", "Ш", "Щ", "З", "Ф", "Ы",
     "В", "А", "П", "Р", "О", "Л", "Д", "Ж", "Х", "Ъ", "Я", "Ч", "С", "М", "И", "Т", "Ь", "Б", "Ю", "Э", ",", "."},
};

static const char *const french_ca[3][45] = {
    {"@", "!", "?", "\"", "'", "-", "_", "/", "\\", "&", "*", "q", "w", "e", "r",
     "t", "y", "u", "i",  "o", "p", "a", "s", "d",  "f", "g", "h", "j", "k", "l",
     ",", ".", ";", "z",  "x", "c", "v", "b", "n",  "m", ":", "´", "`", "^", "¨"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "%", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "(", ")", "€", "Z", "X", "C", "V", "B", "N", "M", "$", "´", "`", "^", "¨"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "=", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "+", "-", "×", "Z", "X", "C", "V", "B", "N", "M", "÷", "´", "`", "^", "¨"},
};

static const char *const spanish_mx[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "¡", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "ñ", "´", "¨", "z", "x", "c", "v", "b", "n", "m", "@", ",", ".", "-", "+"},
    {"!", "\"", "$", "%", "&", "/", "(", ")", "=", "?", "¿", "Q", "W", "E",  "R",
     "T", "Y",  "U", "I", "O", "P", "A", "S", "D", "F", "G", "H", "J", "K",  "L",
     "Ñ", "º",  "ª", "Z", "X", "C", "V", "B", "N", "M", "#", ";", ":", "\\", "*"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "¡", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "Ñ", "´", "¨", "Z", "X", "C", "V", "B", "N", "M", "€", ",", ".", "_", "'"},
};

static const char *const portuguese_br[3][45] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "a", "s",
     "d", "f", "g", "h", "j", "k", "l", "ç", "~", "^", "z", "x", "c", "v", "b", "n", "m", ",", ".", ";", "´", "`"},
    {"\"", "!", "#", "$", "%", "¨", "&", "*", "(", ")", "+",  "Q", "W", "E", "R",
     "T",  "Y", "U", "I", "O", "P", "A", "S", "D", "F", "G",  "H", "J", "K", "L",
     "Ç",  "[", "{", "Z", "X", "C", "V", "B", "N", "M", "\\", "/", "=", "]", "}"},
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "_", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "A", "S",
     "D", "F", "G", "H", "J", "K", "L", "Ç", "@", "ª", "Z", "X", "C", "V", "B", "N", "M", "<", ">", ":", "?", "º"},
};

struct KeyboardLanguageData {
    const char *name;
    const char *captions[5];
    const char *const (*letters)[45];
};

static const KeyboardLanguageData languages[KEYBOARD_LANGUAGE_COUNT] = {
    {"English", {"English", "ABC", "More", "Symbol", ""}, nullptr},
    {"日本語", {"日本語", "ABC", "あいう", "記号", ""}, nullptr},
    {"English", {"English", "ABC", "More", "Symbol", ""}, english},
    {"Français", {"Français", "ABC", "Autres", "Symboles", ""}, french},
    {"Deutsch", {"Deutsch", "ABC", "Mehr", "Symbole", ""}, german},
    {"Italiano", {"Italiano", "ABC", "Altro", "Simboli", ""}, italian},
    {"Español", {"Español", "ABC", "Más", "Símbolos", ""}, spanish},
    {"Nederlands", {"Nederlands", "ABC", "Meer", "Symbool", ""}, dutch},
    {"Português", {"Português", "ABC", "Mais", "Símbolo", ""}, portuguese},
    {"Русский", {"Русский", "ABC", "Ещё", "Символ", "АБВ"}, russian},
    {"Français", {"Français", "ABC", "Autres", "Symboles", ""}, french_ca},
    {"Español", {"Español", "ABC", "Más", "Símbolos", ""}, spanish_mx},
    {"Português", {"Português", "ABC", "Á", "Símbolo", ""}, portuguese_br},
};

const char *keyboard_language_name(unsigned language) {
    return languages[language < static_cast<int>(KEYBOARD_LANGUAGE_COUNT) ? language
                                                                          : static_cast<int>(KEYBOARD_LANGUAGE_EN_US)]
        .name;
}

const char *keyboard_language_caption(unsigned language, KeyboardLanguageCaption caption) {
    if (language >= KEYBOARD_LANGUAGE_COUNT || static_cast<unsigned>(caption) > KEYBOARD_CAPTION_CYRILLIC) {
        return "";
    }
    return languages[language].captions[caption];
}

const char *keyboard_language_letter(unsigned language, unsigned index, unsigned caps, int use_cyrillic) {
    if (language < KEYBOARD_LANGUAGE_EN_GB || language >= KEYBOARD_LANGUAGE_COUNT || index >= 45) {
        return "";
    }
    const char *const(*letters)[45] = languages[language].letters;
    if (use_cyrillic && language == KEYBOARD_LANGUAGE_RUSSIAN) {
        letters = cyrillic;
    }
    return letters[caps <= 2 ? caps : 0][index];
}

unsigned keyboard_language_for_locale(const char *locale) {
    if (!locale || !locale[0] || !locale[1]) {
        return KEYBOARD_LANGUAGE_EN_US;
    }
    if ((locale[2] == '_' || locale[2] == '-') && locale[3] && locale[4]) {
        if (locale[0] == 'f' && locale[1] == 'r' && locale[3] == 'C' && locale[4] == 'A') {
            return KEYBOARD_LANGUAGE_FRENCH_CA;
        }
        if (locale[0] == 'e' && locale[1] == 's' && locale[3] == 'M' && locale[4] == 'X') {
            return KEYBOARD_LANGUAGE_SPANISH_MX;
        }
        if (locale[0] == 'p' && locale[1] == 't' && locale[3] == 'B' && locale[4] == 'R') {
            return KEYBOARD_LANGUAGE_PORTUGUESE_BR;
        }
    }
    static const struct {
        char prefix[3];
        unsigned language;
    } mapping[] = {{"ja", KEYBOARD_LANGUAGE_JAPANESE},   {"fr", KEYBOARD_LANGUAGE_FRENCH},
                   {"de", KEYBOARD_LANGUAGE_GERMAN},     {"it", KEYBOARD_LANGUAGE_ITALIAN},
                   {"es", KEYBOARD_LANGUAGE_SPANISH},    {"nl", KEYBOARD_LANGUAGE_DUTCH},
                   {"pt", KEYBOARD_LANGUAGE_PORTUGUESE}, {"ru", KEYBOARD_LANGUAGE_RUSSIAN}};
    if (locale[0] == 'e' && locale[1] == 'n' && (locale[2] == '_' || locale[2] == '-') && locale[3] == 'G' &&
        locale[4] == 'B') {
        return KEYBOARD_LANGUAGE_EN_GB;
    }
    for (unsigned index = 0; index < sizeof(mapping) / sizeof(*mapping); index++) {
        if (locale[0] == mapping[index].prefix[0] && locale[1] == mapping[index].prefix[1]) {
            return mapping[index].language;
        }
    }
    return KEYBOARD_LANGUAGE_EN_US;
}

unsigned keyboard_language_first_page(unsigned language) {
    if (keyboard_language_is_japanese(language)) {
        return 18;
    }
    return language == KEYBOARD_LANGUAGE_RUSSIAN ? KEYBOARD_PAGE_CYRILLIC : 0;
}

unsigned keyboard_languages_for_locale(const char *locale) {
    unsigned language = keyboard_language_for_locale(locale);
    switch (language) {
        case KEYBOARD_LANGUAGE_JAPANESE:
            return (1u << KEYBOARD_LANGUAGE_JAPANESE) | (1u << KEYBOARD_LANGUAGE_EN_US);
        case KEYBOARD_LANGUAGE_EN_US:
        case KEYBOARD_LANGUAGE_FRENCH_CA:
        case KEYBOARD_LANGUAGE_SPANISH_MX:
        case KEYBOARD_LANGUAGE_PORTUGUESE_BR:
            return (1u << KEYBOARD_LANGUAGE_EN_US) | (1u << KEYBOARD_LANGUAGE_FRENCH_CA) |
                   (1u << KEYBOARD_LANGUAGE_SPANISH_MX) | (1u << KEYBOARD_LANGUAGE_PORTUGUESE_BR);
        default:
            return ((1u << (KEYBOARD_LANGUAGE_RUSSIAN + 1)) - (1u << KEYBOARD_LANGUAGE_EN_GB));
    }
}
