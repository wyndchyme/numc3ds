#ifndef NUMC3DS_KEYBOARD_LAYOUT_H
#define NUMC3DS_KEYBOARD_LAYOUT_H
#include "keyboard_key_ids.h"

/*
 * visible key rectangles from the installed swkbd Keytop_qwerty.bclyt
 * stored key-group rectangles use an eight-pixel upward offset
 * keyboard_layout_key restores the stock root-screen positions
 */
enum {
    UI_KEYBOARD_KEY_GROUP_OFFSET_Y = 8,
    UI_KEYBOARD_KEY_COUNT = 45,
    UI_KEYBOARD_MAIN_KEY_COUNT = 45,
    UI_KEYBOARD_CONTROL_COUNT = 36,
    UI_KEYBOARD_SYMBOL_COUNT = 8,
    UI_KEYBOARD_DELETE_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT,
    UI_KEYBOARD_CAPS_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT + 2,
    UI_KEYBOARD_SHIFT_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT + 3,
    UI_KEYBOARD_COMMAND_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT + 5,
    UI_KEYBOARD_TAB_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT + 8,
    UI_KEYBOARD_ARROW_BEGIN = UI_KEYBOARD_MAIN_KEY_COUNT + 9,
    UI_KEYBOARD_LANGUAGE_INDEX = UI_KEYBOARD_MAIN_KEY_COUNT + 13,
    UI_KEYBOARD_PAGE_INDEX = 63,
    UI_KEYBOARD_PAGE_LEFT_INDEX = 64,
    UI_KEYBOARD_PAGE_RIGHT_INDEX = 65,
    UI_KEYBOARD_MORE_BEGIN = 1,
    UI_KEYBOARD_SYMBOL_BEGIN = 7,
    UI_KEYBOARD_PAGE_COUNT = 21
};

struct UiKeyboardKeyLayout {
    int id;
    int x;
    int y;
    int width;
    int height;
    const char *label;
};

struct UiKeyboardSpriteLayout {
    int x;
    int y;
    int width;
    int height;
    int source_x;
    int source_y;
    int source_width;
    int source_height;
};

#include "keyboard_pages.h"

static const UiKeyboardKeyLayout keyboard_key_layout[UI_KEYBOARD_MAIN_KEY_COUNT + UI_KEYBOARD_CONTROL_COUNT] = {
    /* number row: native N_Key_00..10 and N_Key_Bsp */
    {10, 3, 71, 26, 22, "1"},
    {11, 28, 71, 25, 22, "2"},
    {12, 53, 71, 25, 22, "3"},
    {13, 78, 71, 25, 22, "4"},
    {14, 103, 71, 25, 22, "5"},
    {15, 128, 71, 25, 22, "6"},
    {16, 153, 71, 25, 22, "7"},
    {17, 178, 71, 25, 22, "8"},
    {18, 203, 71, 25, 22, "9"},
    {19, 228, 71, 25, 22, "0"},
    {64, 253, 71, 25, 22, "-"},

    /* QWERTY row: native N_Key_11..20 */
    {20, 3, 93, 29, 22, "q"},
    {21, 32, 93, 25, 22, "w"},
    {22, 57, 93, 25, 22, "e"},
    {23, 82, 93, 25, 22, "r"},
    {24, 107, 93, 25, 22, "t"},
    {25, 132, 93, 25, 22, "y"},
    {26, 157, 93, 25, 22, "u"},
    {27, 182, 93, 25, 22, "i"},
    {28, 207, 93, 25, 22, "o"},
    {29, 232, 93, 25, 22, "p"},

    /* Home row: native N_Key_21..32 */
    {30, 3, 115, 33, 22, "a"},
    {31, 36, 115, 25, 22, "s"},
    {32, 61, 115, 25, 22, "d"},
    {33, 86, 115, 25, 22, "f"},
    {34, 111, 115, 25, 22, "g"},
    {35, 136, 115, 25, 22, "h"},
    {36, 161, 115, 25, 22, "j"},
    {37, 186, 115, 25, 22, "k"},
    {38, 211, 115, 25, 22, "l"},
    {65, 236, 115, 25, 22, ":"},
    {66, 261, 115, 25, 22, "["},
    {67, 286, 115, 31, 22, "]"},

    /* bottom letter row: native N_Key_33..44 */
    {39, 3, 137, 37, 22, "z"},
    {40, 40, 137, 25, 22, "x"},
    {41, 65, 137, 25, 22, "c"},
    {42, 90, 137, 25, 22, "v"},
    {43, 115, 137, 25, 22, "b"},
    {44, 140, 137, 25, 22, "n"},
    {45, 165, 137, 25, 22, "m"},
    {68, 190, 137, 25, 22, ","},
    {52, 215, 137, 25, 22, "."},
    {69, 240, 137, 25, 22, "'"},
    {51, 265, 137, 25, 22, "/"},
    {60, 290, 137, 27, 22, "@"},

    /* native backspace, enter, case, shift, space and dictionary slots */
    {KEYBOARD_KEY_BACKSPACE, 278, 71, 39, 22, ""},
    {KEYBOARD_KEY_ENTER, 257, 93, 60, 22, "Enter"},
    {KEYBOARD_KEY_CAPS, 3, 159, 56, 22, "Caps"},
    {KEYBOARD_KEY_SHIFT, 58, 159, 55, 22, "Shift"},
    {KEYBOARD_KEY_SPACE, 113, 159, 100, 22, "Space"},
    {KEYBOARD_KEY_COMMAND, 273, 192, 44, 22, "CMD"},

    /* native bottom strip dimensions, the game actions stay Back and Send */
    {KEYBOARD_KEY_CANCEL, 0, 217, 160, 23, "Back"},
    {KEYBOARD_KEY_SUBMIT, 160, 217, 160, 23, "Send"},

    /* Game-only controls sit above the stock key group */
    {KEYBOARD_KEY_TAB, 3, 192, 44, 22, "Tab"},
    {KEYBOARD_KEY_LEFT, 191, 11, 29, 29, ""},
    {KEYBOARD_KEY_UP, 221, 11, 29, 29, ""},
    {KEYBOARD_KEY_DOWN, 251, 11, 29, 29, ""},
    {KEYBOARD_KEY_RIGHT, 281, 11, 29, 29, ""},

    /* stock dictionary/language slot */
    {KEYBOARD_KEY_LANGUAGE, 213, 159, 104, 22, "English"},

    /* KeytopModeSelect P_ktpMode_00..03, in root screen coordinates */
    {KEYBOARD_KEY_ALPHABET, 54, 192, 72, 22, "ABC"},
    {KEYBOARD_KEY_MORE, 124, 192, 72, 22, "More"},
    {KEYBOARD_KEY_SYMBOL, 194, 192, 72, 22, "Symbol"},
    {-1, 0, 0, 0, 0, ""},
    {KEYBOARD_KEY_PAGE_NEXT_GROUP, 232, 159, 56, 22, ""},
    /* LncArw_00 B_arwL_00/B_arwR_00, Screen edges clip these rectangles */
    {KEYBOARD_KEY_PAGE_PREVIOUS, -7, 95, 32, 64, ""},
    {KEYBOARD_KEY_PAGE_NEXT, 296, 95, 32, 64, ""}};

static inline int keyboard_layout_label_offset_y(const char *label) {
    /* Align punctuation with the eight-pixel lowercase body, preserve the comma's descender */
    if (label[0] == '.' && label[1] == '\0') {
        return 3;
    }
    if (label[0] == ',' && label[1] == '\0') {
        return 4;
    }
    return 0;
}

#endif
