#include "keyboard_text_touch.h"
#include "keyboard_textbox.h"

static int absolute(int v) {
    return v < 0 ? -v : v;
}
static int minimum(int a, int b) {
    return a < b ? a : b;
}
static int maximum(int a, int b) {
    return a > b ? a : b;
}
static int clamp(int v, int low, int high) {
    if (v < low) {
        return low;
    } else {
        if (v > high) {
            return high;
        } else {
            return v;
        }
    }
}
static int combining(unsigned c) {
    return (c >= 0x300 && c <= 0x36f) || c == 0x3099 || c == 0x309a || (c >= 0xfe00 && c <= 0xfe0f) ||
           (c >= 0x1f3fb && c <= 0x1f3ff) || (c >= 0xe0100 && c <= 0xe01ef);
}
static int boundary(unsigned previous, unsigned c, int regional) {
    if (!previous) {
        return 1;
    }
    if (combining(c) || c == 0x200d || previous == 0x200d) {
        return 0;
    }
    if (previous >= 0x1f1e6 && previous <= 0x1f1ff && c >= 0x1f1e6 && c <= 0x1f1ff) {
        return !(regional & 1);
    }
    return 1;
}
static int category(unsigned c) {
    if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
        return 0;
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '\'' || c == 0x2019 ||
        (c >= 0xc0 && c <= 0x2af && c != 0xd7 && c != 0xf7)) {
        return 1;
    }
    return 2;
}
void keyboard_text_hit_begin(KeyboardTextHit *hit, int x, int y, int first_row) {
    hit->x = clamp(x, KEYBOARD_TEXT_X, KEYBOARD_TEXT_X + KEYBOARD_TEXT_WIDTH);
    hit->row = first_row + clamp((y - KEYBOARD_TEXT_Y) / KEYBOARD_TEXT_LINE_HEIGHT, 0, KEYBOARD_TEXT_ROWS - 1);
    hit->distance = 0x7fffffff;
    hit->index = 0;
    hit->previous = hit->regional = 0;
}
static void consider(KeyboardTextHit *hit, unsigned index, int x, int row) {
    int distance = absolute(row - hit->row) * 1024 + absolute(x - hit->x);
    if (distance < hit->distance || (distance == hit->distance && static_cast<int>(index) > hit->index)) {
        hit->distance = distance;
        hit->index = static_cast<int>(index);
    }
}
void keyboard_text_hit_feed(KeyboardTextHit *hit, unsigned index, int x, int row, int advance, unsigned cp) {
    if (boundary(static_cast<unsigned>(hit->previous), cp, hit->regional)) {
        consider(hit, index, x, row);
        if (index && row != hit->previous_row && hit->previous != '\n') {
            consider(hit, index, hit->previous_x + hit->previous_width, hit->previous_row);
        }
    }
    hit->regional = cp >= 0x1f1e6 && cp <= 0x1f1ff ? hit->regional + 1 : 0;
    hit->previous = static_cast<int>(cp);
    hit->previous_x = x;
    hit->previous_row = row;
    hit->previous_width = advance;
}
int keyboard_text_hit_end(KeyboardTextHit *hit, unsigned count, int x, int row) {
    consider(hit, count, x, row);
    return hit->index;
}
static void word_flush(KeyboardTextWord *word) {
    if (word->target >= word->run_start && word->target < word->index) {
        word->start = word->run_start;
        word->end = word->index;
        word->found = 1;
    }
}
void keyboard_text_word_begin(KeyboardTextWord *word, unsigned target) {
    word->target = target;
    word->index = word->start = word->end = word->run_start = word->previous = word->regional = 0;
    word->category = -1;
    word->found = 0;
}
void keyboard_text_word_feed(KeyboardTextWord *word, unsigned cp) {
    int kind = category(cp);
    if (word->index && boundary(word->previous, cp, static_cast<int>(word->regional)) &&
        (kind != word->category || kind == 2)) {
        word_flush(word);
        word->run_start = word->index;
    }
    if (!word->index || boundary(word->previous, cp, static_cast<int>(word->regional))) {
        word->category = kind;
    }
    word->index++;
    word->regional = cp >= 0x1f1e6 && cp <= 0x1f1ff ? word->regional + 1 : 0;
    word->previous = cp;
}
void keyboard_text_word_end(KeyboardTextWord *word) {
    if (word->target == word->index && word->index) {
        word->target--;
    }
    word_flush(word);
    if (!word->found) {
        word->start = word->end = word->target;
    }
}
int keyboard_text_handle_hit(int x, int y, int sx, int sy, int ex, int ey) {
    int start = absolute(x - sx) <= 6 && absolute(y - sy) <= 7;
    int end = absolute(x - ex) <= 6 && absolute(y - ey) <= 7;
    if (start && end) {
        return absolute(x - sx) + absolute(y - sy) <= absolute(x - ex) + absolute(y - ey) ? 0 : 1;
    }
    if (start) {
        return 0;
    } else {
        if (end) {
            return 1;
        } else {
            return -1;
        }
    }
}
void keyboard_text_touch_reset(KeyboardTextTouch *touch) {
    unsigned char *p = reinterpret_cast<unsigned char *>(touch);
    for (unsigned i = 0; i < sizeof(*touch); i++) {
        p[i] = 0;
    }
}
static void select_range(KeyboardTextTouch *t, int anchor, int focus) {
    t->anchor = anchor;
    t->caret = focus;
    t->start = minimum(anchor, focus);
    t->end = maximum(anchor, focus);
}
void keyboard_text_touch_event(KeyboardTextTouch *t, unsigned event, int x, int y, int index, unsigned time, int handle,
                               int word_start, int word_end, int count, int start, int end, int caret) {
    t->scroll = 0;
    if (event == KEYBOARD_TOUCH_DOWN) {
        t->original_start = start;
        t->original_end = end;
        t->original_caret = caret;
        t->active = 1;
        t->menu = 0;
        t->down_x = t->x = x;
        t->scroll_y = t->down_y = t->y = y;
        t->down_time = t->scroll_time = time;
        t->down_index = index;
        t->word_start = word_start;
        t->word_end = word_end;
        t->count = count;
        t->tap_count =
            time - t->last_tap_time < 350 && absolute(x - t->last_tap_x) < 5 && absolute(y - t->last_tap_y) < 5
                ? t->tap_count + 1
                : 1;
        t->mode = handle >= 0 ? 1 : 0;
        select_range(t, handle == 0 ? end : handle == 1 ? start : index, index);
        if (handle < 0 && t->tap_count >= 3) {
            select_range(t, 0, count);
            t->mode = 1;
        } else if (handle < 0 && t->tap_count == 2) {
            select_range(t, word_start, word_end);
            t->mode = 1;
        }
        return;
    }
    if (!t->active) {
        return;
    }
    t->x = x;
    t->y = y;
    if (event == KEYBOARD_TOUCH_MENU) {
        select_range(t, t->word_start, t->word_end);
        t->mode = 1;
        t->active = 0;
        t->menu = 1;
        t->tap_count = 0;
        return;
    }
    if (event == KEYBOARD_TOUCH_CANCEL) {
        select_range(t, t->original_start, t->original_end);
        t->caret = t->original_caret;
        t->active = t->menu = 0;
        return;
    }
    if (!t->mode && event == KEYBOARD_TOUCH_TICK && time - t->down_time >= 450) {
        select_range(t, t->word_start, t->word_end);
        t->mode = 1;
        t->tap_count = 0;
    }
    if (event == KEYBOARD_TOUCH_MOVE) {
        if (!t->mode && (absolute(x - t->down_x) >= 4 || absolute(y - t->down_y) >= 4)) {
            t->mode = absolute(y - t->down_y) > absolute(x - t->down_x) * 2 ? 2 : 1;
            if (t->mode == 2) {
                select_range(t, t->original_start, t->original_end);
                t->caret = t->original_caret;
            }
            t->tap_count = 0;
        }
        if (t->mode == 1) {
            select_range(t, t->anchor, index);
        }
        if (t->mode == 2) {
            t->scroll = (t->scroll_y - y) / KEYBOARD_TEXT_LINE_HEIGHT;
            t->scroll_y -= t->scroll * KEYBOARD_TEXT_LINE_HEIGHT;
        }
    }
    if (t->mode == 1 && event == KEYBOARD_TOUCH_TICK && time - t->scroll_time >= 80) {
        t->scroll = y < KEYBOARD_TEXT_Y + 3                                                     ? -1
                    : y >= KEYBOARD_TEXT_Y + KEYBOARD_TEXT_ROWS * KEYBOARD_TEXT_LINE_HEIGHT - 3 ? 1
                                                                                                : 0;
        t->scroll_time = time;
        if (t->scroll) {
            select_range(t, t->anchor, index);
        }
    }
    if (event == KEYBOARD_TOUCH_UP) {
        if (!t->mode) {
            select_range(t, index, index);
        }
        t->menu = t->mode == 1 && (t->end > t->start || time - t->down_time >= 450);
        t->last_tap_time = time;
        t->last_tap_x = x;
        t->last_tap_y = y;
        t->active = 0;
    }
}

int keyboard_text_menu_rect(int x, int y, unsigned item, unsigned field) {
    int rectangle[4] = {
        clamp(x - 108, KEYBOARD_TEXT_X, KEYBOARD_TEXT_X + KEYBOARD_TEXT_WIDTH - 216) + static_cast<int>(item) * 54,
        clamp(y >= 26 ? y - 24 : y + 18, 2, KEYBOARD_SUGGESTION_Y - 24), 54, 22};
    return item < 4 && field < 4 ? rectangle[field] : -1;
}
int keyboard_text_menu_hit(int x, int y, int ax, int ay) {
    for (unsigned i = 0; i < 4; i++) {
        int left = keyboard_text_menu_rect(ax, ay, i, 0);
        int top = keyboard_text_menu_rect(ax, ay, i, 1);
        if (x >= left && x < left + 54 && y >= top && y < top + 22) {
            return static_cast<int>(i);
        }
    }
    return -1;
}
