#include "ui_text_layout.h"

#include "ui_layout_math.h"
#include "ui_text_wrap.h"

static int measure_slice(void *font, const char *source, unsigned start, unsigned end) {
    u32 handle = 0;
    u32 scratch = 0;
    char text[152];
    unsigned length = end - start;
    if (length >= sizeof(text)) {
        length = sizeof(text) - 1;
    }
    cp(text, source + start, length);
    text[length] = 0;
    (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&handle, text, &scratch);
    int width = font ? (reinterpret_cast<TextWidth>(SEAM_TextWidth))(font, &handle, 0, 1.f) : static_cast<int>(length);
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&handle);
    return width;
}

unsigned ui_text_wrap_line(void *font, const char *source, unsigned start, int width, char *line, unsigned capacity,
                           unsigned *next) {
    return ui_wrap_formatted_text(measure_slice, font, source, start, width, line, capacity, next);
}

unsigned ui_text_wrap_input_line(void *font, const char *source, unsigned start, int width, char *line,
                                 unsigned capacity, unsigned *next) {
    return ui_wrap_text(measure_slice, font, source, start, width, line, capacity, next, 1);
}

static int measure_line(void *font, const char *line) {
    u32 handle = 0;
    u32 scratch = 0;
    (reinterpret_cast<StrCtor>(SEAM_StrCtor))(&handle, line, &scratch);
    int width =
        font ? (reinterpret_cast<TextWidth>(SEAM_TextWidth))(font, &handle, 0, 1.f) : static_cast<int>(text_len(line));
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(&handle);
    return width;
}

unsigned ui_text_ellipsize(void *font, char *line, unsigned capacity, int max_width, int force) {
    if (!line || !capacity) {
        return 0;
    }
    unsigned length = ui_copy_utf8(line, capacity, line);
    if (!force && measure_line(font, line) <= max_width) {
        return length;
    }
    char dots[4] = "...";
    unsigned count = 3;
    while (count && (count >= capacity || measure_line(font, dots) > max_width)) {
        dots[--count] = 0;
    }
    if (!count) {
        line[0] = 0;
        return 0;
    }
    for (;;) {
        if (length + count < capacity) {
            cp(line + length, dots, count + 1);
            if (measure_line(font, line) <= max_width) {
                return length + count;
            }
        }
        line[length] = 0;
        unsigned previous = 0;
        for (unsigned at = 0; at < length; at = ui_text_next_token(line, at)) {
            previous = at;
        }
        length = previous;
    }
}
