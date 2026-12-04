#ifndef NUMC3DS_SHARED_KEYBOARD_TEXTBOX_H
#define NUMC3DS_SHARED_KEYBOARD_TEXTBOX_H

enum {
    KEYBOARD_TEXTBOX_X = 0,
    KEYBOARD_TEXTBOX_Y = 0,
    KEYBOARD_TEXTBOX_WIDTH = 320,
    KEYBOARD_TEXTBOX_HEIGHT = 60,
    KEYBOARD_SUGGESTION_Y = 59,
    KEYBOARD_SUGGESTION_HEIGHT = 20,
    KEYBOARD_TEXT_X = 20,
    KEYBOARD_TEXT_Y = 4,
    KEYBOARD_TEXT_WIDTH = 250,
    KEYBOARD_TEXT_LINE_HEIGHT = 18,
    KEYBOARD_TEXT_ROWS = 3
};

struct KeyboardTextPosition {
    int x, row;
};

void keyboard_textbox_reset(KeyboardTextPosition *pen);
KeyboardTextPosition keyboard_textbox_step(KeyboardTextPosition *pen, int advance, int newline);
int keyboard_textbox_first_row(int caret_row);
int keyboard_textbox_rect(unsigned rectangle, unsigned field);
int keyboard_textbox_control(unsigned control, unsigned field);
int keyboard_textbox_hit_control(int x, int y);
int keyboard_textbox_hit_text(int x, int y);

#endif
