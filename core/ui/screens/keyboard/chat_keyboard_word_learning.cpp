#include "chat_keyboard_internal.h"
#include "../../../../shared/keyboard/ime/ime_word_span.h"

void chat_keyboard_learn_word(unsigned caret) {
    ChatKeyboard *keyboard = chat_keyboard;
    if (!keyboard || keyboard_language_is_japanese(keyboard->language) || !chat_keyboard_dictionary_enabled() ||
        !caret || keyboard->editor.text[0] == '/') {
        return;
    }
    KeyboardEditor *editor = &keyboard->editor;
    ImeWordSpan span;
    ime_word_begin(&span, caret);
    for (unsigned i = 0; i < editor->length; i++) {
        ime_word_feed(&span, editor->text[i]);
    }
    ime_word_finish(&span);
    if (!span.found || span.end != caret) {
        return;
    }
    unsigned bytes = 0;
    int already_learned = keyboard->context_end == caret;
    for (unsigned i = 0; i < caret; i++) {
        char encoded[4];
        unsigned count = keyboard_utf8_encode(editor->text[i], encoded);
        for (unsigned j = 0; already_learned && j < count; j++) {
            if (keyboard->context_prefix[bytes + j] != encoded[j]) {
                already_learned = 0;
            }
        }
        bytes += count;
    }
    if (already_learned && !keyboard->context_prefix[bytes]) {
        return;
    }
    ime_set_language(chat_keyboard_ime(), chat_keyboard_ime_language());
    chat_keyboard_alphabetic_context(span.start);
    if (ime_learn_text(chat_keyboard_ime(), span.key, text_len(span.key)) < 0) {
        return;
    }
    keyboard->context_end = caret;
    bytes = 0;
    for (unsigned i = 0; i < caret; i++) {
        bytes += keyboard_utf8_encode(editor->text[i], keyboard->context_prefix + bytes);
    }
    keyboard->context_prefix[bytes] = 0;
}
