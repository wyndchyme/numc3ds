#include "chat_keyboard_internal.h"
#include "../../../../shared/keyboard/ime/ime_word_span.h"

void chat_keyboard_alphabetic_context(unsigned start) {
    ChatKeyboard *keyboard = chat_keyboard;
    int words[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT] = {};
    int lengths[HELIBOARD_CONTEXT] = {};
    unsigned end = start;
    for (unsigned count = 0; count < HELIBOARD_CONTEXT && end; count++) {
        while (end && (keyboard->editor.text[end - 1] == ' ' || keyboard->editor.text[end - 1] == '\t')) {
            end--;
        }
        unsigned begin = end;
        while (begin) {
            unsigned cp = keyboard->editor.text[begin - 1];
            if (!ime_word_letter(cp) && cp != '\'' && cp != 0x2019 && cp != '-') {
                break;
            }
            begin--;
        }
        if (begin == end || end - begin > HELIBOARD_WORD_LIMIT) {
            break;
        }
        lengths[count] = end - begin;
        for (unsigned index = begin; index < end; index++) {
            unsigned cp = keyboard->editor.text[index];
            words[count][index - begin] = cp == 0x2019 ? '\'' : cp;
        }
        end = begin;
    }
    ime_alphabetic_context(chat_keyboard_ime(), words, lengths);
}
