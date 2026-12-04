#ifndef NUMC3DS_KEYBOARD_EDITOR_H
#define NUMC3DS_KEYBOARD_EDITOR_H
enum { KEYBOARD_EDITOR_LIMIT_EXCEEDED = -2 };
enum { KEYBOARD_EDITOR_CAPACITY = 32768 };
struct KeyboardEditor {
    unsigned text[KEYBOARD_EDITOR_CAPACITY], length, cursor, start, end;
    unsigned composing, composition_start, composition_end, script;
    unsigned limit, character_limit, enter_submits, tab_enabled, changed, generation;
    int action, error;
};
enum { KEYBOARD_EDITOR_SUBMIT = 1, KEYBOARD_EDITOR_CANCEL, KEYBOARD_EDITOR_TAB, KEYBOARD_EDITOR_COMMAND };
unsigned keyboard_utf8_decode(const char *, unsigned *);
unsigned keyboard_utf8_encode(unsigned, char *);
void keyboard_editor_reset(KeyboardEditor *, unsigned limit, int enter_submits);
int keyboard_editor_set(KeyboardEditor *, const char *);
/* import an existing field, replacing invalid UTF-8 and fitting its input limits */
void keyboard_editor_import(KeyboardEditor *, const char *);
int keyboard_editor_replace(KeyboardEditor *, unsigned start, unsigned end, const char *);
unsigned keyboard_editor_text(const KeyboardEditor *, char *, unsigned capacity);
void keyboard_editor_commit(KeyboardEditor *);
void keyboard_editor_select(KeyboardEditor *, unsigned start, unsigned end, unsigned caret);
void keyboard_editor_apply(KeyboardEditor *, const char *operation, const char *text, int id, unsigned time);
#endif
