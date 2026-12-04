#include "ui_heap.h"
#include "../../../../diagnostics/messages.h"
#include "chat_keyboard_internal.h"
#include "../../../../shared/keyboard/ime/ime_word_span.h"
constinit static void *engine{};
constinit static void *engine_allocation{};
void *chat_keyboard_ime() {
    if (!engine) {
        unsigned bytes = ime_session_size();
        engine_allocation = ui_heap_alloc(bytes + 7);
        if (!engine_allocation) {
            diagnostic_message(DIAGNOSTIC_KEYBOARD_IME_ALLOCATION_FAILED);
            return nullptr;
        }
        engine = reinterpret_cast<void *>(
            ((reinterpret_cast<__UINTPTR_TYPE__>(engine_allocation) + 7) & ~static_cast<__UINTPTR_TYPE__>(7)));
        if (engine && ime_initialize(engine, bytes) < 0) {
            diagnostic_message(DIAGNOSTIC_KEYBOARD_IME_INITIALIZATION_FAILED);
            ui_heap_free(engine_allocation);
            engine_allocation = nullptr;
            engine = nullptr;
        }
    }
    return engine;
}
static void validate_context(unsigned start) {
    ChatKeyboard *k = chat_keyboard;
    if (k->context_end == ~0u) {
        return;
    }
    unsigned bytes = 0;
    int matches = 1;
    for (unsigned i = 0; i < k->context_end && i < k->editor.length; i++) {
        char encoded[4];
        unsigned count = keyboard_utf8_encode(k->editor.text[i], encoded);
        for (unsigned j = 0; matches && j < count; j++) {
            if (!k->context_prefix[bytes + j] || k->context_prefix[bytes + j] != encoded[j]) {
                matches = 0;
            }
        }
        bytes += count;
    }
    if (start != k->context_end || !matches || k->context_prefix[bytes]) {
        ime_context_reset(engine);
        k->context_end = ~0u;
    }
}
void chat_keyboard_query() {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    ImeWordSpan span;
    if (k->converting || k->query_generation == e->generation) {
        return;
    }
    k->query_generation = e->generation;
    if (!chat_keyboard_dictionary_enabled()) {
        return;
    }
    k->candidates_dirty = 1;
    k->query[0] = 0;
    if (e->length && e->text[0] == '/') {
        ime_set_language(engine, IME_ENGLISH);
        ime_context_reset(engine);
        ime_query(engine, "", 0, 0);
        return;
    }
    if (!e->composing) {
        ime_word_begin(&span, e->start != e->end ? e->end : e->cursor);
        for (unsigned i = 0; i < e->length; i++) {
            ime_word_feed(&span, e->text[i]);
        }
        ime_word_finish(&span);
        if (span.found && (e->start == e->end || (e->start == span.start && e->end == span.end))) {
            validate_context(span.start);
            k->range_start = span.start;
            k->range_end = span.end;
            copy_text(k->query, span.key, 204);
            ime_set_language(engine, keyboard_language_is_japanese(k->language) ? static_cast<int>(IME_ENGLISH)
                                                                                : chat_keyboard_ime_language());
            chat_keyboard_alphabetic_context(span.start);
            ime_query(engine, k->query, text_len(k->query), 0);
            return;
        }
    }
    unsigned start = e->composing ? e->composition_start : e->cursor;
    if (!e->composing && e->cursor != k->context_end) {
        while (start && e->text[start - 1] >= 0x3041 && e->text[start - 1] <= 0x30fc) {
            start--;
        }
    }
    validate_context(start);
    k->range_start = start;
    k->range_end = e->cursor;
    unsigned size = 0;
    for (unsigned i = start; i < e->cursor; i++) {
        if (e->text[i] < 0x3041 || e->text[i] > 0x30fc) {
            size = 0;
            break;
        }
        if (size + 4 >= sizeof(k->query)) {
            size = 0;
            break;
        }
        size += keyboard_utf8_encode(e->text[i], k->query + size);
    }
    k->query[size] = 0;
    ime_set_language(engine, chat_keyboard_ime_language());
    if (!keyboard_language_is_japanese(k->language)) {
        chat_keyboard_alphabetic_context(start);
    }
    ime_query(engine, k->query, size, 0);
}
static int replace_suggestion(ChatKeyboard *k, const char *value) {
    KeyboardEditor *e = &k->editor;
    unsigned bytes = text_len(value);
    if (!keyboard_language_is_japanese(k->language) && bytes && value[bytes - 1] != ' ' &&
        (k->range_end == e->length || e->text[k->range_end] == ' ')) {
        char spaced[IME_UTF8_CAPACITY + 1];
        cp(spaced, value, bytes);
        spaced[bytes] = ' ';
        spaced[bytes + 1] = 0;
        unsigned end = k->range_end + (k->range_end < e->length);
        if (keyboard_editor_replace(e, k->range_start, end, spaced) == 0) {
            return 0;
        }
        if (e->error != KEYBOARD_EDITOR_LIMIT_EXCEEDED) {
            return -1;
        }
        e->error = 0;
    }
    return keyboard_editor_replace(e, k->range_start, k->range_end, value);
}
void chat_keyboard_pick(int index, int confirm) {
    ChatKeyboard *k = chat_keyboard;
    KeyboardEditor *e = &k->editor;
    if (index < 0 || index >= ime_count(engine)) {
        return;
    }
    if (k->converting && !confirm) {
        ime_choose(engine, static_cast<unsigned>(index));
        return;
    }
    /* keep an input-limit failure from learning or discarding the composition */
    const char *value =
        k->converting ? ime_conversion_text(engine) : ime_candidate(engine, static_cast<unsigned>(index));
    if (replace_suggestion(k, value) < 0) {
        return;
    }
    if (ime_commit(engine, static_cast<unsigned>(index)) < 0) {
        return;
    }
    e->composing = 0;
    k->converting = 0;
    k->context_end = e->cursor;
    unsigned bytes = 0;
    for (unsigned i = 0; i < e->cursor; i++) {
        bytes += keyboard_utf8_encode(e->text[i], k->context_prefix + bytes);
    }
    k->context_prefix[bytes] = 0;
    k->touch.menu = 0;
    k->query_generation = ~e->generation;
    chat_keyboard_sync();
    chat_keyboard_notify(UI_KEYBOARD_CHANGED);
}
void chat_keyboard_ime_space() {
    ChatKeyboard *k = chat_keyboard;
    if (!chat_keyboard_dictionary_enabled()) {
        chat_keyboard_action("space", " ", KEYBOARD_KEY_SPACE);
        return;
    }
    k->candidates_dirty = 1;
    KeyboardEditor *e = &k->editor;
    if (k->converting) {
        ime_bar_move(engine, 1);
        return;
    }
    if (e->composing == 2) {
        unsigned start = e->composition_start;
        keyboard_editor_commit(e);
        e->composing = 1;
        e->composition_start = start;
        e->composition_end = e->cursor;
        k->query_generation = ~e->generation;
        chat_keyboard_query();
    }
    if (keyboard_language_is_japanese(k->language) && k->query[0] && ime_count(engine) &&
        e->text[k->range_start] >= 0x3041) {
        if (ime_query(engine, k->query, text_len(k->query), 1) >= 0) {
            k->converting = 1;
        }
    } else {
        chat_keyboard_action("space", " ", KEYBOARD_KEY_SPACE);
    }
}
