#include "keyboard_textbox_view.h"
#include "keyboard_textbox.h"

static int last_first(int rows) {
    return rows > KEYBOARD_TEXT_ROWS ? rows - KEYBOARD_TEXT_ROWS : 0;
}
static int clamp(int row, int maximum) {
    if (row < 0) {
        return 0;
    } else {
        if (row > maximum) {
            return maximum;
        } else {
            return row;
        }
    }
}

void keyboard_textbox_view_reset(KeyboardTextboxView *view) {
    view->first = 0;
    view->rows = 1;
}

int keyboard_textbox_view_layout(KeyboardTextboxView *view, int caret_row, int total_rows, int edited) {
    if (total_rows < 1) {
        total_rows = 1;
    }
    view->rows = total_rows;
    if (edited) {
        caret_row = clamp(caret_row, total_rows - 1);
        if (caret_row < view->first) {
            view->first = caret_row;
        }
        if (caret_row >= view->first + KEYBOARD_TEXT_ROWS) {
            view->first = caret_row - KEYBOARD_TEXT_ROWS + 1;
        }
    }
    view->first = clamp(view->first, last_first(total_rows));
    return view->first;
}

void keyboard_textbox_view_scroll(KeyboardTextboxView *view, int direction) {
    view->first = clamp(view->first + direction, last_first(view->rows));
}

int keyboard_textbox_view_thumb(const KeyboardTextboxView *view, unsigned field) {
    int height = 0;
    int top = 2;
    int track = KEYBOARD_SUGGESTION_Y - 4;
    if (view->rows > KEYBOARD_TEXT_ROWS) {
        height = track * KEYBOARD_TEXT_ROWS / view->rows;
        if (height < 4) {
            height = 4;
        }
        top += view->first * (track - height) / (view->rows - KEYBOARD_TEXT_ROWS);
    }
    {
        int rectangle[4] = {280, top, 3, height};
        return field < 4 ? rectangle[field] : -1;
    }
}
