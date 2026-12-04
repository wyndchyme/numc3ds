#include "sign_editor_text.h"
#include "ui_heap.h"
#include "ui_types.h"
#include "../../../../shared/keyboard/keyboard_editor.h"

namespace {
constexpr unsigned editor_line_bytes = 256;
// TextEditScreen accepts lines narrower than 90 pixels in its native font
constexpr int maximum_line_width = 90;

struct LineSlice {
    unsigned start;
    unsigned length;
};

struct SignTextLines {
    LineSlice lines[SIGN_LINE_COUNT];
    unsigned length;
};

bool split_lines(const char *text, unsigned capacity, SignTextLines *result) {
    *result = {};
    unsigned line = 0;
    for (unsigned at = 0; text[at]; at++) {
        if (at == capacity) {
            return false;
        }
        result->length = at + 1;
        if (text[at] == '\n') {
            if (line + 1 == SIGN_LINE_COUNT) {
                return false;
            }
            result->lines[++line].start = at + 1;
        } else {
            result->lines[line].length++;
        }
    }
    return true;
}

void set_cursor(SignEditorText *editor, unsigned cursor) {
    unsigned at = 0;
    unsigned start = 0;
    editor->line = 0;
    while (at < cursor && editor->accepted[at]) {
        if (editor->accepted[at++] == '\n') {
            editor->line++;
            start = at;
        }
    }
    editor->cursor = at;
    editor->line_cursor = at - start;
}

void copy_line(SignEditorText *editor, const char *text, const LineSlice &line) {
    cp(editor->line_buffer, text + line.start, line.length);
    editor->line_buffer[line.length] = 0;
}
}  // namespace

int sign_editor_text_open(SignEditorText *editor, const SignEditSession *session, int selected_line) {
    sign_editor_text_close(editor);
    if (static_cast<unsigned>(selected_line) >= SIGN_LINE_COUNT) {
        return 0;
    }
    const char *lines[SIGN_LINE_COUNT];
    unsigned lengths[SIGN_LINE_COUNT];
    unsigned total = SIGN_LINE_COUNT - 1;
    int last_line = selected_line;
    for (int line = 0; line < SIGN_LINE_COUNT; line++) {
        lines[line] = sign_edit_session_line(session, line);
        lengths[line] = text_len(lines[line]);
        if (lengths[line] > KEYBOARD_EDITOR_CAPACITY - total) {
            return 0;
        }
        for (unsigned at = 0; at < lengths[line]; at++) {
            if (lines[line][at] == '\n' || lines[line][at] == '\r') {
                return 0;
            }
        }
        total += lengths[line];
        if (lengths[line] && line > last_line) {
            last_line = line;
        }
    }
    editor->capacity = editor_line_bytes * SIGN_LINE_COUNT + SIGN_LINE_COUNT - 1;
    if (total > editor->capacity) {
        editor->capacity = total;
    }
    editor->accepted = static_cast<char *>(ui_heap_alloc(2 * (editor->capacity + 1)));
    if (!editor->accepted) {
        *editor = {};
        return 0;
    }
    editor->line_buffer = editor->accepted + editor->capacity + 1;
    unsigned length = 0;
    unsigned cursor = 0;
    for (int line = 0; line <= last_line; line++) {
        cp(editor->accepted + length, lines[line], lengths[line]);
        length += lengths[line];
        if (line == selected_line) {
            cursor = length;
        }
        if (line < last_line) {
            editor->accepted[length++] = '\n';
        }
    }
    editor->accepted[length] = 0;
    set_cursor(editor, cursor);
    return 1;
}

void sign_editor_text_close(SignEditorText *editor) {
    if (editor->accepted) {
        ui_heap_free(editor->accepted);
    }
    *editor = {};
}

int sign_editor_text_update(SignEditorText *editor, const SignEditSession *session, void *font, const char *text,
                            unsigned cursor) {
    if (!streq(editor->accepted, text)) {
        SignTextLines parsed;
        if (!split_lines(text, editor->capacity, &parsed)) {
            return 0;
        }
        for (int line = 0; line < SIGN_LINE_COUNT; line++) {
            copy_line(editor, text, parsed.lines[line]);
            if (!streq(editor->line_buffer, sign_edit_session_line(session, line))) {
                u32 value;
                make_str(&value, editor->line_buffer);
                const int width = reinterpret_cast<TextWidth>(SEAM_TextWidth)(font, &value, 1, 1.0f);
                drop_str(&value);
                if (width >= maximum_line_width) {
                    return 0;
                }
            }
        }
        for (int line = 0; line < SIGN_LINE_COUNT; line++) {
            copy_line(editor, text, parsed.lines[line]);
            if (!streq(editor->line_buffer, sign_edit_session_line(session, line))) {
                sign_edit_session_set_line(session, line, editor->line_buffer);
            }
        }
        cp(editor->accepted, text, parsed.length + 1);
    }
    set_cursor(editor, cursor);
    return 1;
}
