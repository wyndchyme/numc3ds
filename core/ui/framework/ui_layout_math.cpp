#include "ui_layout_math.h"

int ui_parse_integer(const char *text, int *value) {
    unsigned magnitude = 0;

    if (!text || !*text || !value) {
        return 0;
    }
    int negative = *text == '-';
    if (negative || *text == '+') {
        text++;
    }
    if (!*text) {
        return 0;
    }
    unsigned int limit = negative ? 2147483648u : 2147483647u;
    while (*text) {
        if (*text < '0' || *text > '9') {
            return 0;
        }
        unsigned int digit = static_cast<unsigned>(*text++ - '0');
        if (magnitude > (limit - digit) / 10u) {
            return 0;
        }
        magnitude = magnitude * 10u + digit;
    }
    if (negative) {
        *value = magnitude == 2147483648u ? (-2147483647 - 1) : -static_cast<int>(magnitude);
    } else {
        *value = static_cast<int>(magnitude);
    }
    return 1;
}

unsigned ui_text_next_token(const char *text, unsigned offset) {
    unsigned end = offset + 1;
    unsigned char byte = static_cast<unsigned char>(text[offset]);
    if (!byte) {
        return offset;
    }
    if ((byte == 0x1Eu || byte == 0xA7u) && text[end]) {
        return end + 1;
    }
    if (byte == 0xC2u && static_cast<unsigned char>(text[end]) == 0xA7u && text[end + 1]) {
        return end + 2;
    }
    while (text[end] && (static_cast<unsigned char>(text[end]) & 0xC0u) == 0x80u) {
        end++;
    }
    return end;
}

unsigned ui_copy_utf8(char *destination, unsigned capacity, const char *source) {
    unsigned length = 0;
    if (!destination || !capacity) {
        return 0;
    }
    if (source) {
        while (source[length]) {
            unsigned end = ui_text_next_token(source, length);
            if (end >= capacity) {
                break;
            }
            for (unsigned int index = length; index < end; index++) {
                destination[index] = source[index];
            }
            length = end;
        }
    }
    destination[length] = 0;
    return length;
}

int ui_scroll_clamp(int offset, int content_height, int viewport_height) {
    int maximum = content_height - viewport_height;
    if (maximum < 0) {
        maximum = 0;
    }
    if (offset < 0) {
        return 0;
    }
    return offset > maximum ? maximum : offset;
}

int ui_scroll_reveal(int offset, int top, int height, int viewport_height) {
    if (top < offset || height >= viewport_height) {
        return top;
    }
    if (top + height > offset + viewport_height) {
        return top + height - viewport_height;
    }
    return offset;
}

UiRect ui_layout_column(UiRect row, unsigned column, unsigned columns, int spacing) {
    UiRect result = row;
    if (!columns || column >= columns || spacing < 0) {
        result.width = 0;
        return result;
    }
    int available = row.width - (static_cast<int>(columns) - 1) * spacing;
    if (available < 0) {
        result.width = 0;
        return result;
    }
    result.x += static_cast<int>(column) * available / static_cast<int>(columns) + static_cast<int>(column) * spacing;
    result.width = static_cast<int>(column + 1) * available / static_cast<int>(columns) -
                   static_cast<int>(column) * available / static_cast<int>(columns);
    return result;
}

int ui_rect_contains(UiRect rectangle, int x, int y) {
    return x >= rectangle.x && y >= rectangle.y && x < rectangle.x + rectangle.width &&
           y < rectangle.y + rectangle.height;
}
