#ifndef NUMC3DS_KEYBOARD_TEXTBOX_VIEW_H
#define NUMC3DS_KEYBOARD_TEXTBOX_VIEW_H

struct KeyboardTextboxView {
    int first, rows;
};
void keyboard_textbox_view_reset(KeyboardTextboxView *view);
int keyboard_textbox_view_layout(KeyboardTextboxView *view, int caret_row, int total_rows, int edited);
void keyboard_textbox_view_scroll(KeyboardTextboxView *view, int direction);
int keyboard_textbox_view_thumb(const KeyboardTextboxView *view, unsigned field);
#endif
