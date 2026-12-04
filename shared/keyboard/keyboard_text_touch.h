#ifndef NUMC3DS_KEYBOARD_TEXT_TOUCH_H
#define NUMC3DS_KEYBOARD_TEXT_TOUCH_H

struct KeyboardTextHit {
    int x, row, distance, index, previous, regional, previous_x, previous_row, previous_width;
};
struct KeyboardTextWord {
    unsigned target, index, start, end, run_start, previous, regional;
    int category, found;
};
struct KeyboardTextTouch {
    int active, mode, anchor, caret, start, end, menu, scroll;
    int x, y, down_x, down_y, scroll_y, down_index, word_start, word_end, count;
    int original_start, original_end, original_caret, tap_count, last_tap_x, last_tap_y;
    unsigned down_time, last_tap_time, scroll_time;
};
enum {
    KEYBOARD_TOUCH_DOWN,
    KEYBOARD_TOUCH_MOVE,
    KEYBOARD_TOUCH_UP,
    KEYBOARD_TOUCH_TICK,
    KEYBOARD_TOUCH_CANCEL,
    KEYBOARD_TOUCH_MENU
};

void keyboard_text_hit_begin(KeyboardTextHit *, int x, int y, int first_row);
void keyboard_text_hit_feed(KeyboardTextHit *, unsigned index, int x, int row, int advance, unsigned codepoint);
int keyboard_text_hit_end(KeyboardTextHit *, unsigned count, int x, int row);
void keyboard_text_word_begin(KeyboardTextWord *, unsigned target);
void keyboard_text_word_feed(KeyboardTextWord *, unsigned codepoint);
void keyboard_text_word_end(KeyboardTextWord *);
int keyboard_text_handle_hit(int x, int y, int start_x, int start_y, int end_x, int end_y);
void keyboard_text_touch_reset(KeyboardTextTouch *);
void keyboard_text_touch_event(KeyboardTextTouch *, unsigned event, int x, int y, int index, unsigned time, int handle,
                               int word_start, int word_end, int count, int start, int end, int caret);
int keyboard_text_menu_rect(int anchor_x, int anchor_y, unsigned item, unsigned field);
int keyboard_text_menu_hit(int x, int y, int anchor_x, int anchor_y);
#endif
