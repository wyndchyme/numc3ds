#include "keyboard_text_clipboard.h"
int keyboard_text_clipboard_set(KeyboardTextClipboard *clipboard, const char *text, unsigned length) {
    if (!clipboard || (!text && length) || length >= KEYBOARD_CLIPBOARD_CAPACITY) {
        return -1;
    }
    for (unsigned i = 0; i < length;) {
        unsigned cp = static_cast<unsigned char>(text[i++]);
        unsigned extra = 0;
        unsigned minimum = 0;
        if (!cp) {
            return -1;
        }
        if (cp >= 0xc2 && cp <= 0xdf) {
            cp &= 31;
            extra = 1;
            minimum = 0x80;
        } else if (cp >= 0xe0 && cp <= 0xef) {
            cp &= 15;
            extra = 2;
            minimum = 0x800;
        } else if (cp >= 0xf0 && cp <= 0xf4) {
            cp &= 7;
            extra = 3;
            minimum = 0x10000;
        } else if (cp >= 0x80) {
            return -1;
        }
        if (extra > length - i) {
            return -1;
        }
        while (extra--) {
            unsigned c = static_cast<unsigned char>(text[i++]);
            if ((c & 0xc0) != 0x80) {
                return -1;
            }
            cp = (cp << 6) | (c & 63);
        }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
            return -1;
        }
    }
    for (unsigned i = 0; i < length; i++) {
        clipboard->text[i] = text[i];
    }
    clipboard->text[length] = 0;
    clipboard->length = length;
    return 0;
}
