#include "ui_text_wrap.h"

#include "ui_layout_math.h"
#include "../text/ui_text_format.h"

unsigned ui_wrap_text(UiTextMeasureFn measure, void *context, const char *source, unsigned start, int max_width,
                      char *line, unsigned capacity, unsigned *next, int preserve_spaces) {
    unsigned boundaries[152];
    unsigned count = 0;
    int hard_break = 0;

    if (next) {
        *next = start;
    }
    if (!line || !capacity) {
        return 0;
    }
    line[0] = 0;
    if (!source) {
        return 0;
    }
    if (!preserve_spaces) {
        while (source[start] == ' ') {
            start++;
        }
    }
    unsigned int offset = start;
    while (source[offset] && count < 151) {
        if (source[offset] == '\n' || source[offset] == '\r') {
            hard_break = 1;
            break;
        }
        unsigned int end = ui_text_next_token(source, offset);
        if (end - start >= capacity || end - start >= 152) {
            break;
        }
        boundaries[count++] = end;
        offset = end;
    }
    if (!count) {
        if (hard_break) {
            offset++;
            if (source[offset - 1] == '\r' && source[offset] == '\n') {
                offset++;
            }
            if (next) {
                *next = offset;
            }
        }
        return 0;
    }
    unsigned int low = 0;
    unsigned int high = count;
    while (low < high) {
        unsigned middle = (low + high + 1) / 2;
        if (!measure || max_width <= 0 || measure(context, source, start, boundaries[middle - 1]) <= max_width) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    if (!low) {
        low = 1;
    }
    unsigned int fit_end = boundaries[low - 1];
    unsigned int line_end = fit_end;
    if (source[fit_end] && !(hard_break && low == count)) {
        for (unsigned int index = fit_end; index > start; index--) {
            if (source[index - 1] == ' ') {
                line_end = preserve_spaces ? index : index - 1;
                break;
            }
        }
    }
    if (line_end == start) {
        line_end = fit_end;
    }
    unsigned int length = line_end - start;
    for (unsigned index = 0; index < length; index++) {
        line[index] = source[start + index];
    }
    if (!preserve_spaces) {
        while (length && line[length - 1] == ' ') {
            length--;
        }
    }
    line[length] = 0;
    offset = line_end;
    if (hard_break && low == count && offset == fit_end) {
        offset++;
        if (source[offset - 1] == '\r' && source[offset] == '\n') {
            offset++;
        }
    } else if (!preserve_spaces) {
        while (source[offset] == ' ') {
            offset++;
        }
    }
    if (next) {
        *next = offset;
    }
    return length;
}

namespace {
struct FormattedMeasure {
    UiTextMeasureFn measure;
    void *context;
    char prefix[11];
    unsigned length;
};

int measure_formatted(void *context, const char *source, unsigned start, unsigned end) {
    const auto &formatted = *static_cast<const FormattedMeasure *>(context);
    char text[152];
    unsigned length = 0;
    for (unsigned index = 0; index < formatted.length; index++) {
        text[length++] = formatted.prefix[index];
    }
    for (unsigned index = start; index < end; index++) {
        text[length++] = source[index];
    }
    text[length] = 0;
    return formatted.measure(formatted.context, text, 0, length);
}
}  // namespace

unsigned ui_wrap_formatted_text(UiTextMeasureFn measure, void *context, const char *source, unsigned start,
                                int max_width, char *line, unsigned capacity, unsigned *next) {
    if (!source || !line || !capacity) {
        return ui_wrap_text(measure, context, source, start, max_width, line, capacity, next, 0);
    }
    FormattedMeasure formatted{measure, context, {}, 0};
    formatted.length = ui_text_format_prefix(formatted.prefix, sizeof(formatted.prefix), source, start);
    const unsigned available = capacity < 152 ? capacity : 152;
    if (formatted.length >= available) {
        line[0] = 0;
        if (next) {
            *next = start;
        }
        return 0;
    }
    unsigned consumed = 0;
    const unsigned length =
        ui_wrap_text(measure ? measure_formatted : nullptr, &formatted, source + start, 0, max_width,
                     line + formatted.length, available - formatted.length, &consumed, 0);
    if (next) {
        *next = start + consumed;
    }
    for (unsigned index = 0; index < formatted.length; index++) {
        line[index] = formatted.prefix[index];
    }
    return length + formatted.length;
}
