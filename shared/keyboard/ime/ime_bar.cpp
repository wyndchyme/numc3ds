#include "ime_internal.h"
#include "../keyboard_textbox.h"
#include "../keyboard_text_touch.h"

enum { IME_BAR_CONVERT_WIDTH = 48 };

/* keep the stock row, with contiguous controls spanning the key group */
int ime_bar_bounds(void *memory, int x, int y, int width, int height) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (x < 0 || y < 0 || height < 8 || width < IME_BAR_CONVERT_WIDTH + 2 * height + 24 || width > 320 - x ||
        height > 240 - y) {
        return -1;
    }
    s->bar_bounds[0] = x;
    s->bar_bounds[1] = y;
    s->bar_bounds[2] = width;
    s->bar_bounds[3] = height;
    return 0;
}
void ime_bar_width(void *memory, unsigned i, int width) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (i < s->count) {
        s->widths[i] = width < 0 ? 0 : width;
    }
}
void ime_bar_layout(void *memory) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    const int left = s->bar_bounds[0] + (s->language != IME_JAPANESE ? 0 : IME_BAR_CONVERT_WIDTH);
    const int right = s->bar_bounds[0] + s->bar_bounds[2] - 2 * s->bar_bounds[3];
    if (!s->count) {
        s->bar_count = s->bar_first = s->bar_next = 0;
        return;
    }
    unsigned first = s->bar_first < s->count ? s->bar_first : 0;
    for (unsigned attempt = 0; attempt < 2; attempt++) {
        int x = left;
        unsigned count = 0;
        unsigned visible = 0;
        while (count < s->count && count < 12) {
            unsigned index = (first + count) % s->count;
            int width = s->widths[index] + 12;
            if (width < 24) {
                width = 24;
            }
            if (width > right - left) {
                width = right - left;
            }
            if (count && x + width > right) {
                break;
            }
            s->slots[count][0] = static_cast<int>(index);
            s->slots[count][1] = x;
            s->slots[count][2] = s->bar_bounds[1];
            s->slots[count][3] = width;
            s->slots[count][4] = s->bar_bounds[3];
            if (index == s->selected) {
                visible = 1;
            }
            x += width;
            count++;
        }
        if (visible || attempt) {
            if (count) {
                s->slots[count - 1][3] += right - x;
            }
            s->bar_first = first;
            s->bar_next = (first + count) % s->count;
            s->bar_count = count;
            return;
        }
        first = s->selected;
    }
}

int ime_bar_value(const void *memory, unsigned slot, unsigned field) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return slot < s->bar_count && field < 5 ? s->slots[slot][field] : -1;
}
int ime_bar_count(const void *memory) {
    return static_cast<int>((static_cast<const ImeSession *>(memory))->bar_count);
}
int ime_bar_selected(const void *memory) {
    return static_cast<int>((static_cast<const ImeSession *>(memory))->selected);
}
int ime_bar_touch(void *memory, unsigned event, int x, int y) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    unsigned hit = 0;
    if (event != KEYBOARD_TOUCH_CANCEL) {
        for (unsigned i = 0; i < s->bar_count; i++) {
            const int *slot = s->slots[i];
            if (x >= slot[1] && x < slot[1] + slot[3] && y >= slot[2] && y < slot[2] + slot[4]) {
                hit = static_cast<unsigned>(slot[0]) + 1;
                break;
            }
        }
    }
    if (event == KEYBOARD_TOUCH_DOWN) {
        s->bar_touch_origin = hit;
    }
    s->bar_pressed = hit == s->bar_touch_origin ? hit : 0;
    int candidate = s->bar_pressed ? static_cast<int>(s->bar_pressed) - 1 : -1;
    if (event == KEYBOARD_TOUCH_UP || event == KEYBOARD_TOUCH_CANCEL) {
        s->bar_touch_origin = s->bar_pressed = 0;
    }
    return candidate;
}
int ime_bar_highlight(const void *memory, int focused) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    if (s->bar_pressed && s->bar_pressed <= s->count) {
        return static_cast<int>(s->bar_pressed) - 1;
    }
    return focused && s->count ? static_cast<int>(s->selected) : -1;
}
int ime_bar_select(void *memory, unsigned index) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (index >= s->count) {
        return -1;
    }
    ime_choose(s, index);
    ime_bar_layout(s);
    return 0;
}
void ime_bar_move(void *memory, int direction) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s->count) {
        return;
    }
    if (direction < 0) {
        s->selected = s->selected ? s->selected - 1 : s->count - 1;
    } else {
        s->selected = (s->selected + 1) % s->count;
    }
    if (s->count) {
        ime_choose(s, s->selected);
    }
    ime_bar_layout(s);
}
int ime_bar_can_scroll(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && s->count > 1 && s->bar_count < s->count;
}
void ime_bar_scroll(void *memory, int direction) {
    ime_bar_touch(memory, KEYBOARD_TOUCH_CANCEL, 0, 0);
    if (!ime_bar_can_scroll(memory)) {
        return;
    }
    ImeSession *s = static_cast<ImeSession *>(memory);
    unsigned first;
    if (direction < 0) {
        if (s->bar_first) {
            first = s->bar_first - 1;
        } else {
            first = s->count - 1;
        }
    } else {
        first = (s->bar_first + 1) % s->count;
    }
    ime_choose(s, first);
    s->bar_first = first;
    ime_bar_layout(s);
}
void ime_bar_page(void *memory, int direction) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s->count) {
        return;
    }
    if (direction < 0) {
        s->selected = s->bar_first ? s->bar_first - 1 : s->count - 1;
    } else {
        s->selected = s->bar_next < s->count ? s->bar_next : 0;
    }
    if (s->count) {
        ime_choose(s, s->selected);
    }
    ime_bar_layout(s);
}

int ime_bar_control(const void *memory, unsigned control, unsigned field) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    int rectangle[4] = {s->bar_bounds[0], s->bar_bounds[1], s->bar_bounds[2], s->bar_bounds[3]};
    if (control == 1) {
        rectangle[2] = s->language != IME_JAPANESE ? 0 : IME_BAR_CONVERT_WIDTH;
    }
    if (control == 2 || control == 3) {
        rectangle[0] += rectangle[2] - (4 - static_cast<int>(control)) * rectangle[3];
        rectangle[2] = rectangle[3];
    }
    return control < 4 && field < 4 ? rectangle[field] : -1;
}
