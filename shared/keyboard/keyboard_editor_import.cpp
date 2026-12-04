#include "keyboard_editor.h"

void keyboard_editor_import(KeyboardEditor *editor, const char *text) {
    unsigned length = 0;
    unsigned total = 0;
    while (text && *text && length < KEYBOARD_EDITOR_CAPACITY) {
        unsigned consumed;
        unsigned codepoint = keyboard_utf8_decode(text, &consumed);
        if (!consumed) {
            codepoint = 0xFFFD;
            consumed = 1;
        }
        if (codepoint == '\r') {
            if (text[consumed] == '\n') {
                consumed++;
            }
            codepoint = '\n';
        }
        char encoded[4];
        unsigned bytes = keyboard_utf8_encode(codepoint, encoded);
        if (bytes > editor->limit - total || (editor->character_limit && length >= editor->character_limit)) {
            break;
        }
        editor->text[length++] = codepoint;
        total += bytes;
        text += consumed;
    }
    editor->length = editor->cursor = editor->start = editor->end = length;
    editor->composing = 0;
    editor->action = editor->error = 0;
    editor->changed = 1;
    editor->generation++;
}
