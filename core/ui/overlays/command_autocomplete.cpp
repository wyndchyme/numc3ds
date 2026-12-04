#include "keyboard_ui.h"
#include "ui_heap.h"
#include "command_autocomplete.h"
#include "intellisense_handler.h"
#include "internal.h"

constinit static u32 state_autocomplete_scroll{};

constinit static void *state_intellisense_handler{};

static IntellisenseHandler *handler() {
    IntellisenseHandler *value = static_cast<IntellisenseHandler *>(state_intellisense_handler);
    if (!value) {
        value = static_cast<IntellisenseHandler *>(ui_heap_alloc(sizeof(*value)));
        if (!value) {
            return nullptr;
        }
        intellisense_handler_init(value);
        state_intellisense_handler = value;
    }
    return value;
}

void command_autocomplete_reset() {
    IntellisenseHandler *value = handler();
    if (value) {
        intellisense_handler_clear_messages(value);
        intellisense_handler_reset_tab_complete_progress(value);
    }
    state_autocomplete_scroll = 0;
}

void command_autocomplete_destroy() {
    IntellisenseHandler *value = static_cast<IntellisenseHandler *>(state_intellisense_handler);
    if (!value) {
        return;
    }
    intellisense_handler_destroy(value);
    ui_heap_free(value);
    state_intellisense_handler = nullptr;
    state_autocomplete_scroll = 0;
}

void command_autocomplete_update(void *screen) {
    IntellisenseHandler *value = handler();
    if (!value) {
        return;
    }
    intellisense_handler_reset_tab_complete_progress(value);
    intellisense_handler_update(value, screen, ui_keyboard_state().text, ui_keyboard_state().cursor);
    state_autocomplete_scroll = 0;
}

int command_autocomplete_apply(void *screen) {
    IntellisenseHandler *value = handler();
    UiKeyboardState *keyboard = ui_keyboard_session();
    return value && keyboard
               ? intellisense_handler_handle_tab_complete(value, screen, keyboard->text, &keyboard->length,
                                                          &keyboard->cursor, keyboard->input_limit)
               : 0;
}

int command_autocomplete_active() {
    IntellisenseHandler *value = handler();
    return value && intellisense_handler_get_display_count(value) != 0;
}
unsigned command_autocomplete_count() {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_get_display_count(value) : 0;
}
unsigned command_autocomplete_selected() {
    return 0;
}
unsigned command_autocomplete_scroll() {
    return state_autocomplete_scroll;
}
void command_autocomplete_set_scroll(unsigned scroll) {
    state_autocomplete_scroll = scroll;
}
const char *command_autocomplete_option(unsigned index) {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_get_auto_complete_text(value, index) : "";
}
const void *command_autocomplete_item(unsigned index) {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_get_auto_complete_item(value, index) : nullptr;
}
unsigned command_autocomplete_match_start(unsigned index) {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_get_auto_complete_match_start(value, index) : 0;
}
unsigned command_autocomplete_match_length(unsigned index) {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_get_auto_complete_match_length(value, index) : 0;
}
int command_autocomplete_is_syntax_information(unsigned index) {
    IntellisenseHandler *value = handler();
    return value ? intellisense_handler_is_syntax_information(value, index) : 0;
}
