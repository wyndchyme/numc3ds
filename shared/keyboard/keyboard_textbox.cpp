#include "keyboard_textbox.h"

void keyboard_textbox_reset(KeyboardTextPosition *pen) {
    pen->x = KEYBOARD_TEXT_X;
    pen->row = 0;
}

KeyboardTextPosition keyboard_textbox_step(KeyboardTextPosition *pen, int advance, int newline) {
    KeyboardTextPosition position;
    if (advance < 0) {
        advance = 0;
    }
    if (!newline && pen->x > KEYBOARD_TEXT_X && pen->x + advance > KEYBOARD_TEXT_X + KEYBOARD_TEXT_WIDTH) {
        pen->x = KEYBOARD_TEXT_X;
        pen->row++;
    }
    position = *pen;
    if (newline) {
        pen->x = KEYBOARD_TEXT_X;
        pen->row++;
    } else {
        pen->x += advance;
    }
    return position;
}

int keyboard_textbox_first_row(int caret_row) {
    return caret_row >= KEYBOARD_TEXT_ROWS ? caret_row - KEYBOARD_TEXT_ROWS + 1 : 0;
}

int keyboard_textbox_rect(unsigned rectangle, unsigned field) {
    static const int rectangles[][4] = {
        {KEYBOARD_TEXTBOX_X, KEYBOARD_TEXTBOX_Y, KEYBOARD_TEXTBOX_WIDTH, KEYBOARD_SUGGESTION_Y},
        {KEYBOARD_TEXT_X, KEYBOARD_TEXT_Y, KEYBOARD_TEXT_WIDTH, KEYBOARD_TEXT_LINE_HEIGHT * KEYBOARD_TEXT_ROWS}};
    return rectangle < 2 && field < 4 ? rectangles[rectangle][field] : -1;
}

int keyboard_textbox_control(unsigned control, unsigned field) {
    /* P_scrollUp/P_scrollDown occupy the stock 34-pixel right column */
    enum { height = (KEYBOARD_SUGGESTION_Y + 1) / 2 };
    static const int rectangles[][4] = {{286, 0, 34, height}, {286, height - 1, 34, height}};
    return control < 2 && field < 4 ? rectangles[control][field] : -1;
}

int keyboard_textbox_hit_control(int x, int y) {
    for (unsigned i = 0; i < 2; i++) {
        int left = keyboard_textbox_control(i, 0);
        int top = keyboard_textbox_control(i, 1);
        if (x >= left && x < left + keyboard_textbox_control(i, 2) && y >= top &&
            y < top + keyboard_textbox_control(i, 3)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}
int keyboard_textbox_hit_text(int x, int y) {
    return x >= KEYBOARD_TEXTBOX_X && x < keyboard_textbox_control(0, 0) && y >= KEYBOARD_TEXTBOX_Y &&
           y < KEYBOARD_SUGGESTION_Y;
}
