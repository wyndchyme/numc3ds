#ifndef NUMC3DS_CHAT_KEYBOARD_INTERNAL_H
#define NUMC3DS_CHAT_KEYBOARD_INTERNAL_H
#include "chat_keyboard.h"
#include "keyboard_state.h"
#include "text_entry_state.h"
#include "internal.h"
#include "ui_widgets.h"
#include "../../../../shared/keyboard/keyboard_editor.h"
#include "../../../../shared/keyboard/keyboard_text_touch.h"
#include "../../../../shared/keyboard/keyboard_textbox.h"
#include "../../../../shared/keyboard/keyboard_textbox_view.h"
#include "../../../../shared/keyboard/keyboard_text_clipboard.h"
#include "../../../../shared/keyboard/ime/ime.h"
#include "../../../../shared/keyboard/keyboard_key_ids.h"
#include "../../../../shared/keyboard/keyboard_languages.h"
enum { CHAT_KEYS = 81, CHAT_EXTRA = 22 };
enum {
    CHAT_FOCUS_NONE = -1,
    CHAT_FOCUS_IME_BAR = -1000,
    CHAT_HOLD_NONE = -1,
    CHAT_HOLD_MENU = -2,
    CHAT_HOLD_SCROLL_BASE = 800,
    CHAT_HOLD_SCROLL_UP = 800,
    CHAT_HOLD_SCROLL_DOWN = 801,
    CHAT_HOLD_IME_BASE = 810,
    CHAT_HOLD_IME_CONVERT = 811,
    CHAT_HOLD_IME_PREVIOUS = 812,
    CHAT_HOLD_IME_NEXT = 813,
    CHAT_HOLD_CANDIDATE_BASE = 1000
};
struct ChatKeyboard {
    UiKeyboardState state;
    UiTextEntryState text_entry;
    KeyboardEditor editor;
    KeyboardTextTouch touch;
    KeyboardTextboxView view;
    KeyboardTextPosition *positions;
    KeyboardTextPosition pen;
    unsigned *codepoints;
    unsigned count;
    unsigned glyph_capacity;
    int *widths;
    int first;
    int rows;
    int handle_x[2];
    int handle_y[2];
    unsigned language_options;
    unsigned initial_generation;
    unsigned flags, page, caps, language, layout_generation, query_generation, blink_start;
    unsigned repeat_time, repeat_id;
    u32 activation_hold;
    unsigned terminal_hold;
    int focused, touching, held_id, menu_x, menu_y, converting, language_menu, controller_confirm,
        controller_release_key;
    int touch_x, touch_y;
    int bindings[14];
    unsigned controller_repeat, controller_deadline, delete_deadline, delete_active;
    void *pressed_button;
    unsigned range_start, range_end, context_end, candidates_dirty;
    char *context_prefix;
    void *owner;
    UiKeyboardAction callback;
    UiShared screen;
    void *vtable;
    void *buttons[CHAT_KEYS + CHAT_EXTRA];
    void *draw_order[CHAT_KEYS];
    unsigned draw_count;
    void *sprites[10];
    UiMeshCache background, focus_background;
    void *font;
    unsigned drawn_generation;
    unsigned text_generation;
    char query[205];
    char *preview;
};
extern ChatKeyboard *chat_keyboard;
unsigned chat_keyboard_time();
unsigned chat_keyboard_layout_flags();
void chat_keyboard_notify(int action);
void chat_keyboard_sync();
void chat_keyboard_action(const char *, const char *, int);
void chat_keyboard_layout(void *);
void chat_keyboard_render_bottom(void *, int, int);
void chat_keyboard_release_resources();
void chat_keyboard_touch_down(void *, int, int);
void chat_keyboard_touch_release(void *, int, int);
void chat_keyboard_touch_update(int, int);
void chat_keyboard_key(int);
void chat_keyboard_navigate(void *screen, int source, int direction);
void chat_keyboard_query();
void chat_keyboard_alphabetic_context(unsigned start);
void chat_keyboard_pick(int, int);
void chat_keyboard_ime_space();
void *chat_keyboard_ime();
void chat_keyboard_learn_word(unsigned caret);
void chat_keyboard_learning_load();
void chat_keyboard_learning_save();
void chat_keyboard_learning_tick();
int chat_keyboard_dictionary_enabled();
unsigned chat_keyboard_ime_language();
void chat_keyboard_select_language(unsigned language);
void chat_keyboard_language_navigate(int direction);
void chat_keyboard_language_draw(void *screen, void (*button)(void *, unsigned, int, int, int, int, const char *));
int chat_keyboard_language_hit(int x, int y);
#endif
