#ifndef NUMC3DS_KEYBOARD_TEXT_CLIPBOARD_H
#define NUMC3DS_KEYBOARD_TEXT_CLIPBOARD_H
enum { KEYBOARD_CLIPBOARD_CAPACITY = 32768 };
struct KeyboardTextClipboard {
    char text[KEYBOARD_CLIPBOARD_CAPACITY];
    unsigned length;
};
int keyboard_text_clipboard_set(KeyboardTextClipboard *, const char *, unsigned);
#endif
