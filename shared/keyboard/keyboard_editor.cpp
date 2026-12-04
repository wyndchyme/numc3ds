#include "keyboard_editor.h"
#include "keyboard_romaji_table.h"
#include "../../core/util/string_util.h"
unsigned keyboard_utf8_decode(const char *s, unsigned *bytes) {
    unsigned c = static_cast<unsigned char>(*s);
    unsigned n = 1;
    unsigned more = 0;
    unsigned minimum = 0;
    if (c >= 0xc2 && c <= 0xdf) {
        c &= 31;
        more = 1;
        minimum = 0x80;
    } else if (c >= 0xe0 && c <= 0xef) {
        c &= 15;
        more = 2;
        minimum = 0x800;
    } else if (c >= 0xf0 && c <= 0xf4) {
        c &= 7;
        more = 3;
        minimum = 0x10000;
    } else if (c >= 0x80) {
        *bytes = 0;
        return 0;
    }
    while (more--) {
        unsigned b = static_cast<unsigned char>(s[n++]);
        if ((b & 0xc0) != 0x80) {
            *bytes = 0;
            return 0;
        }
        c = (c << 6) | (b & 63);
    }
    if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
        *bytes = 0;
        return 0;
    }
    *bytes = n;
    return c;
}
unsigned keyboard_utf8_encode(unsigned c, char *s) {
    if (c < 0x80) {
        s[0] = static_cast<char>(c);
        return 1;
    }
    if (c < 0x800) {
        s[0] = static_cast<char>(0xc0 | (c >> 6));
        s[1] = static_cast<char>(0x80 | (c & 63));
        return 2;
    }
    if (c < 0x10000) {
        s[0] = static_cast<char>(0xe0 | (c >> 12));
        s[1] = static_cast<char>(0x80 | ((c >> 6) & 63));
        s[2] = static_cast<char>(0x80 | (c & 63));
        return 3;
    }
    s[0] = static_cast<char>(0xf0 | (c >> 18));
    s[1] = static_cast<char>(0x80 | ((c >> 12) & 63));
    s[2] = static_cast<char>(0x80 | ((c >> 6) & 63));
    s[3] = static_cast<char>(0x80 | (c & 63));
    return 4;
}
static unsigned bytes(unsigned c) {
    if (c < 128) {
        return 1;
    } else {
        if (c < 2048) {
            return 2;
        } else {
            if (c < 65536) {
                return 3;
            } else {
                return 4;
            }
        }
    }
}
static void selection(KeyboardEditor *e) {
    if (e->start == e->end) {
        e->start = e->end = e->cursor;
    }
}
void keyboard_editor_reset(KeyboardEditor *e, unsigned limit, int submit) {
    unsigned char *p = reinterpret_cast<unsigned char *>(e);
    for (unsigned i = 0; i < sizeof(*e); i++) {
        p[i] = 0;
    }
    e->limit = limit;
    e->enter_submits = static_cast<unsigned>(submit);
}
int keyboard_editor_replace(KeyboardEditor *e, unsigned start, unsigned end, const char *text) {
    if (start > end || end > e->length) {
        return -1;
    }
    unsigned count = 0;
    unsigned total = 0;
    unsigned n = 0;
    const char *p = text;
    for (unsigned i = 0; i < e->length; i++) {
        if (i < start || i >= end) {
            total += bytes(e->text[i]);
        }
    }
    while (*p) {
        unsigned c = keyboard_utf8_decode(p, &n);
        if (!n) {
            return e->error = -1;
        }
        p += n;
        if (c == '\r') {
            if (*p == '\n') {
                p++;
            }
            c = '\n';
        }
        total += bytes(c);
        count++;
    }
    unsigned length = e->length - (end - start) + count;
    if (length > KEYBOARD_EDITOR_CAPACITY || total > e->limit || (e->character_limit && length > e->character_limit)) {
        return e->error = KEYBOARD_EDITOR_LIMIT_EXCEEDED;
    }
    if (count > end - start) {
        for (unsigned i = e->length; i > end; i--) {
            e->text[i - 1 + count - (end - start)] = e->text[i - 1];
        }
    } else {
        for (unsigned i = end; i < e->length; i++) {
            e->text[start + count + i - end] = e->text[i];
        }
    }
    p = text;
    count = 0;
    while (*p) {
        unsigned c = keyboard_utf8_decode(p, &n);
        p += n;
        if (c == '\r') {
            if (*p == '\n') {
                p++;
            }
            c = '\n';
        }
        e->text[start + count++] = c;
    }
    e->length = e->length - (end - start) + count;
    e->cursor = start + count;
    e->start = e->end = e->cursor;
    e->changed = 1;
    e->generation++;
    return 0;
}
int keyboard_editor_set(KeyboardEditor *e, const char *text) {
    int rc = keyboard_editor_replace(e, 0, e->length, text);
    if (!rc) {
        e->composing = 0;
    }
    return rc;
}
unsigned keyboard_editor_text(const KeyboardEditor *e, char *out, unsigned capacity) {
    unsigned size = 0;
    for (unsigned i = 0; i < e->length; i++) {
        unsigned n = bytes(e->text[i]);
        if (size + n >= capacity) {
            return 0;
        }
        size += keyboard_utf8_encode(e->text[i], out + size);
    }
    out[size] = 0;
    return size;
}
static void replace_cp(KeyboardEditor *e, unsigned start, unsigned end, unsigned cp) {
    char b[5];
    unsigned n = keyboard_utf8_encode(cp, b);
    b[n] = 0;
    keyboard_editor_replace(e, start, end, b);
}
enum { ROMAJI_WINDOW = 4 };
static int romaji(unsigned c) {
    return (c >= 'a' && c <= 'z') || c == '\'';
}
static const char *romaji_lookup(const unsigned *run, unsigned length) {
    for (unsigned i = 0; i < sizeof(keyboard_romaji_table) / sizeof(*keyboard_romaji_table); i++) {
        const char *key = keyboard_romaji_table[i].roman;
        unsigned j = 0;
        while (j < length && key[j] && key[j] == static_cast<char>(run[j])) {
            j++;
        }
        if (j == length && !key[j]) {
            return keyboard_romaji_table[i].kana;
        }
    }
    return nullptr;
}
/* convert the romaji run at the caret like OpenWnn's letter converter: longest suffix that makes a syllable
   becomes kana, rest stays in the composition so it's still editable and combines w/ later input */
static void romaji_convert(KeyboardEditor *e) {
    unsigned end = e->cursor;
    unsigned start = end;
    unsigned floor = e->composing == 2 ? e->composition_start : end;
    while (start > floor && romaji(e->text[start - 1])) {
        start--;
    }
    unsigned longest = end - start;
    if (longest > ROMAJI_WINDOW) {
        longest = ROMAJI_WINDOW;
    }
    for (unsigned length = longest; length; length--) {
        const char *kana = romaji_lookup(e->text + end - length, length);
        if (!kana) {
            continue;
        }
        char out[16];
        unsigned size = 0;
        unsigned n = 0;
        while (*kana) {
            unsigned cp = keyboard_utf8_decode(kana, &n);
            kana += n;
            if (e->script && cp >= 0x3041 && cp <= 0x3096) {
                cp += 0x60;
            }
            size += keyboard_utf8_encode(cp, out + size);
        }
        out[size] = 0;
        keyboard_editor_replace(e, end - length, end, out);
        return;
    }
}
static void commit(KeyboardEditor *e) {
    e->composing = 0;
}
void keyboard_editor_select(KeyboardEditor *e, unsigned start, unsigned end, unsigned caret) {
    if (start > end || end > e->length || caret > e->length) {
        return;
    }
    if (e->start == start && e->end == end && e->cursor == caret) {
        return;
    }
    e->start = start;
    e->end = end;
    e->cursor = caret;
    e->generation++;
}
static unsigned small(unsigned cp) {
    if (cp == 0x30ab) {
        return 0x30f5;
    }
    if (cp == 0x30f5) {
        return 0x30ab;
    }
    if (cp == 0x30b1) {
        return 0x30f6;
    }
    if (cp == 0x30f6) {
        return 0x30b1;
    }
    static const unsigned pairs[] = {0x3042, 0x3041, 0x3044, 0x3043, 0x3046, 0x3045, 0x3048, 0x3047,
                                     0x304a, 0x3049, 0x3064, 0x3063, 0x3084, 0x3083, 0x3086, 0x3085,
                                     0x3088, 0x3087, 0x308f, 0x308e, 0x30ab, 0x30f5, 0x30b1, 0x30f6};
    unsigned shift = cp >= 0x30a1 && cp <= 0x30f4 ? 0x60 : 0;
    unsigned c = cp - shift;
    for (unsigned i = 0; i < sizeof(pairs) / sizeof(*pairs); i++) {
        if (pairs[i] == c) {
            return pairs[i ^ 1] + shift;
        }
    }
    return cp;
}
static unsigned mark(unsigned cp, unsigned mode) {
    unsigned shift = cp >= 0x30a1 && cp <= 0x30fa ? 0x60 : 0;
    unsigned c = cp - shift;
    unsigned base = c;
    unsigned kind = 0;
    if (c == 0x3094) {
        base = 0x3046;
        kind = 1;
    } else if (c >= 0x304b && c <= 0x3062) {
        base = c - ((c - 0x304b) & 1);
        kind = c != base;
    } else if (c >= 0x3064 && c <= 0x3069) {
        base = c - ((c - 0x3064) & 1);
        kind = c != base;
    } else if (c >= 0x306f && c <= 0x307d) {
        base = c - (c - 0x306f) % 3;
        kind = c - base;
    }
    if (mode == 3) {
        if (kind == 1 && base >= 0x306f && base <= 0x307b) {
            return base + 2 + shift;
        }
        if (kind) {
            return small(base + shift);
        }
        unsigned voiced = mark(cp, 1);
        return voiced != cp ? voiced : small(cp);
    }
    if (mode == 1 && cp >= 0x30ef && cp <= 0x30f2) {
        return cp + 8;
    }
    if (mode == 1 && cp >= 0x30f7 && cp <= 0x30fa) {
        return cp - 8;
    }
    if (kind == mode) {
        return base + shift;
    }
    if (mode == 1 && (base == 0x3046 || (base >= 0x304b && base <= 0x3061) || (base >= 0x3064 && base <= 0x3068) ||
                      (base >= 0x306f && base <= 0x307b))) {
        return (base == 0x3046 ? 0x3094 : base + 1) + shift;
    }
    if (mode == 2 && base >= 0x306f && base <= 0x307b) {
        return base + 2 + shift;
    }
    return cp;
}
static void apply(KeyboardEditor *e, const char *operation, const char *text, int, unsigned) {
    e->action = e->error = e->changed = 0;
    int insert = streq(operation, "insert"), ka = streq(operation, "kana"),
        rom = streq(operation, "romaji-hira") || streq(operation, "romaji-kata"), del = streq(operation, "delete"),
        enter = streq(operation, "enter"), space = streq(operation, "space");
    if (e->start != e->end && (insert || ka || rom || del || enter || space)) {
        commit(e);
        keyboard_editor_replace(e, e->start, e->end, "");
        if (del) {
            return;
        }
    }
    if (rom) {
        unsigned script = streq(operation, "romaji-kata");
        if (e->composing != 2 || e->script != script) {
            unsigned start = e->composing ? e->composition_start : e->cursor;
            commit(e);
            e->composing = 2;
            e->composition_start = start;
            e->composition_end = e->cursor;
            e->script = script;
        }
        for (unsigned j = 0; text[j]; j++) {
            char c = text[j];
            if (c >= 'A' && c <= 'Z') {
                c += 32;
            }
            if ((c >= 'a' && c <= 'z') || c == '\'') {
                char key[2] = {c, 0};
                keyboard_editor_replace(e, e->cursor, e->cursor, key);
                romaji_convert(e);
                e->composition_end = e->cursor;
            } else {
                commit(e);
                const char *converted = c == '.' ? "。" : c == ',' ? "、" : c == '-' ? "ー" : nullptr;
                char b[2] = {c, 0};
                keyboard_editor_replace(e, e->cursor, e->cursor, converted ? converted : b);
                if (c != ' ') {
                    e->composing = 1;
                    e->composition_start = e->cursor - 1;
                    e->composition_end = e->cursor;
                }
            }
        }
    } else if (insert || ka) {
        if (!ka) {
            commit(e);
        } else if (e->composing == 2) {
            commit(e);
        }
        if (ka && !e->composing) {
            e->composing = 1;
            e->composition_start = e->cursor;
        }
        keyboard_editor_replace(e, e->cursor, e->cursor, text);
        if (e->composing) {
            e->composition_end = e->cursor;
        }
    } else if (del) {
        if (e->cursor) {
            keyboard_editor_replace(e, e->cursor - 1, e->cursor, "");
        }
        if (e->composing) {
            e->composition_end = e->cursor;
        }
    } else if (enter) {
        if (e->composing) {
            commit(e);
        } else if (e->enter_submits) {
            e->action = KEYBOARD_EDITOR_SUBMIT;
        } else {
            keyboard_editor_replace(e, e->cursor, e->cursor, "\n");
        }
    } else if (space) {
        commit(e);
        keyboard_editor_replace(e, e->cursor, e->cursor, " ");
    } else if (streq(operation, "small") || streq(operation, "dakuten") || streq(operation, "handakuten")) {
        if (!e->cursor) {
            return;
        }
        if (e->composing == 2) {
            commit(e);
            e->composing = 1;
            e->composition_start = e->cursor - 1;
        }
        unsigned cp = e->text[e->cursor - 1], changed = streq(operation, "small")
                                                            ? small(cp)
                                                            : mark(cp, streq(operation, "dakuten")      ? 1
                                                                       : streq(operation, "handakuten") ? 2
                                                                                                        : 3);
        replace_cp(e, e->cursor - 1, e->cursor, changed);
        if (e->composing) {
            e->composition_end = e->cursor;
        }
    } else if (streq(operation, "commit")) {
        commit(e);
    } else if (streq(operation, "submit")) {
        commit(e);
        e->action = KEYBOARD_EDITOR_SUBMIT;
    } else if (streq(operation, "cancel")) {
        if (e->composing) {
            keyboard_editor_replace(e, e->composition_start, e->composition_end, "");
            e->composing = 0;
        } else {
            e->action = KEYBOARD_EDITOR_CANCEL;
        }
    } else if (streq(operation, "tab")) {
        if (e->tab_enabled) {
            e->action = KEYBOARD_EDITOR_TAB;
        }
    } else if (streq(operation, "command")) {
        commit(e);
        e->action = KEYBOARD_EDITOR_COMMAND;
    } else if (streq(operation, "left") || streq(operation, "right") || streq(operation, "up") ||
               streq(operation, "down")) {
        commit(e);
        int left = streq(operation, "left");
        int right = streq(operation, "right");
        if (left || right) {
            if (e->start != e->end) {
                e->cursor = left ? e->start : e->end;
            } else if (left && e->cursor) {
                e->cursor--;
            } else if (right && e->cursor < e->length) {
                e->cursor++;
            }
        } else {
            unsigned start = e->cursor;
            unsigned next;
            while (start && e->text[start - 1] != '\n') {
                start--;
            }
            unsigned int column = e->cursor - start;
            if (streq(operation, "up") && start) {
                next = --start;
                while (start && e->text[start - 1] != '\n') {
                    start--;
                }
                e->cursor = start + column < next ? start + column : next;
            } else if (streq(operation, "down")) {
                next = e->cursor;
                while (next < e->length && e->text[next] != '\n') {
                    next++;
                }
                if (next < e->length) {
                    start = ++next;
                    while (next < e->length && e->text[next] != '\n') {
                        next++;
                    }
                    e->cursor = start + column < next ? start + column : next;
                }
            }
        }
        e->start = e->end = e->cursor;
        e->generation++;
    }
    selection(e);
}

void keyboard_editor_apply(KeyboardEditor *e, const char *operation, const char *text, int id, unsigned time) {
    unsigned length = e->length;
    unsigned saved_text[length + 1];
    unsigned char saved_fields[sizeof(*e) - sizeof(e->text)];
    for (unsigned i = 0; i < length; i++) {
        saved_text[i] = e->text[i];
    }
    unsigned char *fields = reinterpret_cast<unsigned char *>(e) + sizeof(e->text);
    for (unsigned i = 0; i < sizeof(saved_fields); i++) {
        saved_fields[i] = fields[i];
    }
    e->error = 0;
    if (operation) {
        apply(e, operation, text, id, time);
    } else {
        commit(e);
    }
    if (e->error) {
        int error = e->error;
        for (unsigned i = 0; i < length; i++) {
            e->text[i] = saved_text[i];
        }
        for (unsigned i = 0; i < sizeof(saved_fields); i++) {
            fields[i] = saved_fields[i];
        }
        e->error = error;
        e->changed = e->action = 0;
    }
}

void keyboard_editor_commit(KeyboardEditor *e) {
    keyboard_editor_apply(e, nullptr, "", -1, 0);
}
