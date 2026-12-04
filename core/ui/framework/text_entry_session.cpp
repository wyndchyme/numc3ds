#include "text_entry_session.h"
#include "text_entry_state.h"
#include "chat_keyboard_internal.h"
#include "command_autocomplete.h"
#include "internal.h"
#include "keyboard_ui.h"
#include "text_entry_view.h"
#include "ui_controller_tips.h"

UiTextEntryState *ui_text_entry_state() {
    return chat_keyboard ? &chat_keyboard->text_entry : nullptr;
}

static void filter_text(int initial) {
    UiTextEntryState *entry = ui_text_entry_state();
    if (!entry || !entry->filter || entry->filtering || !ui_keyboard_state().text) {
        return;
    }
    entry->filtering = true;
    unsigned cursor = ui_keyboard_state().cursor;
    if (entry->filter(entry->filter_context, ui_keyboard_state().text, ui_keyboard_state().input_limit + 1, &cursor,
                      initial)) {
        if (ui_text_entry_state() == entry) {
            ui_keyboard_set_text(ui_keyboard_state().text);
            ui_keyboard_set_cursor(cursor);
        }
    }
    if (ui_text_entry_state() == entry) {
        entry->filtering = false;
    }
}

const char *ui_text_entry_title() {
    const UiTextEntryState *entry = ui_text_entry_state();
    return entry && entry->title[0] ? entry->title : "advMode.command";
}

int ui_text_entry_active() {
    const UiTextEntryState *entry = ui_text_entry_state();
    return entry && entry->completion;
}

void ui_text_entry_finish(int accepted) {
    UiTextEntryState *entry = ui_text_entry_state();
    if (!entry || !entry->completion) {
        return;
    }
    UiTextEntryComplete callback = entry->completion;
    void *context = entry->context;
    entry->completion = nullptr;
    entry->context = nullptr;
    entry->filter = nullptr;
    entry->filter_context = nullptr;
    entry->filter_ready = false;
    ui_text_entry_view_reset();
    command_autocomplete_reset();
    callback(context, ui_keyboard_state().text, accepted);
}

static void entry_action(void *screen, int action) {
    UiTextEntryState *entry = ui_text_entry_state();
    if (!entry) {
        return;
    }
    if (action == UI_KEYBOARD_SUBMIT) {
        ui_text_entry_finish(1);
    } else if (action == UI_KEYBOARD_CANCEL) {
        ui_text_entry_finish(0);
    } else if (action == UI_KEYBOARD_DRAW) {
        if (entry->bottom_text) {
            ui_controller_tips_render_standard(screen, 0, 1);
        } else {
            ui_text_entry_draw(screen);
        }
    } else if (action == UI_KEYBOARD_CHANGED) {
        if (entry->filter_ready) {
            filter_text(0);
        }
        command_autocomplete_reset();
    } else if (!entry->bottom_text && (action == UI_KEYBOARD_UP || action == UI_KEYBOARD_DOWN)) {
        ui_text_entry_move_cursor(screen, action == UI_KEYBOARD_UP ? -1 : 1);
    }
}

int ui_text_entry_open(void *owner, const char *initial, unsigned limit, unsigned keyboard_flags,
                       UiTextEntryComplete complete, void *context, const char *title) {
    return ui_text_entry_open_filtered(owner, initial, limit, keyboard_flags, complete, context, nullptr, nullptr,
                                       title);
}

int ui_text_entry_open_filtered(void *owner, const char *initial, unsigned limit, unsigned keyboard_flags,
                                UiTextEntryComplete complete, void *context, UiTextEntryFilter filter,
                                void *filter_context, const char *title) {
    if (ui_text_entry_active() || !complete || ui_keyboard_active()) {
        return 0;
    }
    command_autocomplete_reset();
    if (!ui_keyboard_open(owner, initial, limit, keyboard_flags, entry_action)) {
        return 0;
    }
    UiTextEntryState &entry = *ui_text_entry_state();
    entry.completion = complete;
    entry.context = context;
    entry.filter = filter;
    entry.filter_context = filter_context;
    entry.started = true;
    entry.filter_ready = true;
    entry.bottom_text = !(keyboard_flags & (UI_KEYBOARD_EXTERNAL_TEXT | UI_KEYBOARD_FULL_TEXT_DISPLAY));
    ui_copy_utf8(entry.title, sizeof(entry.title), title ? title : "advMode.command");
    filter_text(1);
    return 1;
}

void ui_text_entry_cancel_owner(void *owner) {
    if (ui_text_entry_active() && chat_keyboard->owner == owner) {
        ui_text_entry_finish(0);
        ui_keyboard_cancel();
    }
}

int ui_text_entry_owner_pending(void *owner) {
    const UiTextEntryState *entry = ui_text_entry_state();
    return entry && entry->started && ui_keyboard_active() && owner && chat_keyboard->owner == owner;
}
