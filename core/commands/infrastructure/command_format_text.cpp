#include "../command_format_text.h"

static unsigned text_length(const char *text) {
    unsigned length = 0;
    while (text && text[length]) {
        length++;
    }
    return length;
}

static int copy_pattern(char *out, unsigned capacity, const char *pattern) {
    unsigned length = text_length(pattern);
    if (!out || !capacity || !pattern || length >= capacity) {
        return 0;
    }
    for (unsigned index = 0; index <= length; index++) {
        out[index] = pattern[index];
    }
    return 1;
}

static int replace_range(char *out, unsigned capacity, unsigned offset, unsigned removed, const char *value) {
    unsigned length = text_length(out);
    unsigned added = text_length(value);
    if (offset > length || removed > length - offset || added >= capacity || length - removed >= capacity - added) {
        return 0;
    }
    if (added > removed) {
        for (unsigned index = length + 1; index > offset + removed; index--) {
            out[index - 1 + added - removed] = out[index - 1];
        }
    } else {
        for (unsigned index = offset + removed; index <= length; index++) {
            out[index + added - removed] = out[index];
        }
    }
    for (unsigned index = 0; index < added; index++) {
        out[offset + index] = value[index];
    }
    return 1;
}

int command_format_fields(char *out, unsigned capacity, const char *pattern, const char *const *values,
                          unsigned count) {
    if (!copy_pattern(out, capacity, pattern)) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        char token[16], digits[10];
        unsigned digit_count = 0, number = index, token_length = 1;
        token[0] = '{';
        do {
            digits[digit_count++] = static_cast<char>('0' + number % 10);
            number /= 10;
        } while (number);
        while (digit_count) {
            token[token_length++] = digits[--digit_count];
        }
        token[token_length++] = '}';
        for (unsigned offset = 0; out[offset];) {
            unsigned matched = 0;
            while (matched < token_length && out[offset + matched] == token[matched]) {
                matched++;
            }
            if (matched == token_length) {
                if (!replace_range(out, capacity, offset, token_length, values[index])) {
                    return 0;
                }
                offset += text_length(values[index]);
            } else {
                offset++;
            }
        }
    }
    return 1;
}
