#ifndef NUMC3DS_KEYBOARD_STATE_H
#define NUMC3DS_KEYBOARD_STATE_H
#include "rt.h"
struct UiKeyboardState {
    void *keyboard_screen;
    void *keyboard_control;
    char *text;
    u32 active;
    u32 keyboard_closing;
    u32 length;
    u32 cursor;
    unsigned input_limit;
};
#endif
