#include "chat_keyboard_internal.h"
#include "keyboard_input.h"
#include "keyboard_sound.h"

static void move_focus(void *screen, int direction) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || k->screen.object != screen) {
        return;
    }
    if (k->converting) {
        k->candidates_dirty = 1;
        u32 hold = 0;
        keyboard_input_sample(&hold, nullptr);
        if (direction < 3) {
            ime_bar_move(chat_keyboard_ime(), direction == 1 ? -1 : 1);
        } else if (hold & KEYBOARD_PAD_R) {
            ime_segment_resize(chat_keyboard_ime(), direction == 3 ? -1 : 1);
        } else {
            int count = static_cast<int>(ime_segment_count(chat_keyboard_ime()));
            if (count) {
                ime_segment_focus(chat_keyboard_ime(), static_cast<unsigned>((ime_segment_active(chat_keyboard_ime()) +
                                                                              (direction == 3 ? -1 : 1) + count) %
                                                                             count));
            }
        }
        return;
    }
    if (k->language_menu) {
        chat_keyboard_language_navigate(direction);
        return;
    }
    if (k->focused == CHAT_FOCUS_IME_BAR) {
        if (direction == 3 || direction == 4) {
            ime_bar_scroll(chat_keyboard_ime(), direction == 3 ? -1 : 1);
        } else if (direction == 2) {
            k->focused = 0;
            k->layout_generation++;
        }
        return;
    }
    int current = k->focused;
    int best = -1;
    int row_score = 0x7fffffff;
    int axis_score = 0x7fffffff;
    int center_score = 0x7fffffff;
    if (current < 0 || current >= CHAT_KEYS) {
        current = 0;
    }
    UiElementView *from = static_cast<UiElementView *>(k->buttons[current]);
    if (!from) {
        return;
    }
    for (int i = 0; i < CHAT_KEYS; i++) {
        UiElementView *to = static_cast<UiElementView *>(k->buttons[i]);
        if (!to || !to->visible || i == current) {
            continue;
        }
        int dx = to->x + to->width / 2 - from->x - from->width / 2,
            dy = to->y + to->height / 2 - from->y - from->height / 2;
        if ((direction == 1 && dy >= 0) || (direction == 2 && dy <= 0) || (direction == 3 && dx >= 0) ||
            (direction == 4 && dx <= 0)) {
            continue;
        }
        if (direction >= 3 && (to->y >= from->y + from->height || from->y >= to->y + to->height)) {
            continue;
        }
        int row = dy < 0 ? -dy : dy;
        int center = dx < 0 ? -dx : dx;
        int x = from->x + from->width / 2;
        int axis = center;
        if (direction < 3) {
            axis = 0;
            if (x < to->x) {
                axis = to->x - x;
            } else if (x >= to->x + to->width) {
                axis = x - to->x - to->width + 1;
            }
        }
        if (row < row_score ||
            (row == row_score && (axis < axis_score || (axis == axis_score && center < center_score)))) {
            row_score = row;
            axis_score = axis;
            center_score = center;
            best = i;
        }
    }
    if (best < 0 && direction == 1 && chat_keyboard_dictionary_enabled() && ime_count(chat_keyboard_ime()) > 0) {
        k->focused = CHAT_FOCUS_IME_BAR;
        return;
    }
    if (best >= 0) {
        k->focused = best;
    }
}
void chat_keyboard_navigate(void *screen, int, int direction) {
    ChatKeyboard *k = chat_keyboard;
    if (!k || k->screen.object != screen || direction < 1 || direction > 4) {
        return;
    }
    u32 hold = 0;
    keyboard_input_sample(&hold, nullptr);
    k->activation_hold &= hold;
    if (k->activation_hold || k->touching) {
        return;
    }
    void *ime = chat_keyboard_ime();
    int focus = k->focused;
    int language = k->language_menu;
    int selected = ime_bar_selected(ime);
    int segment = ime_segment_active(ime);
    int first = ime_bar_value(ime, 0, 0);
    int length = ime_segment_length(ime, static_cast<unsigned>(segment));
    move_focus(screen, direction);
    if (focus != k->focused || language != k->language_menu || selected != ime_bar_selected(ime) ||
        segment != ime_segment_active(ime) || first != ime_bar_value(ime, 0, 0) ||
        length != ime_segment_length(ime, static_cast<unsigned>(ime_segment_active(ime)))) {
        keyboard_sound_play_focus(screen);
    }
}
