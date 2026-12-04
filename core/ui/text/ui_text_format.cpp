#include "ui_text_format.h"

char ui_text_format_normalize_code(unsigned char value) {
    unsigned char c = value;
    if (c >= 'A' && c <= 'Z') {
        c = static_cast<unsigned char>(c + ('a' - 'A'));
    }
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'k' && c <= 'o') || c == 'r') {
        return static_cast<char>(c);
    }
    /* map Bedrock extended format codes to closest supported 3DS codes */
    switch (c) {
        case 'g':
            return '6'; /* Minecoin Gold */
        case 'h':
            return '7'; /* Quartz / Light Gray */
        case 'i':
            return '7'; /* Iron / Light Gray */
        case 'j':
            return '8'; /* Netherite / Dark Gray */
        case 'p':
            return '3'; /* Recovery Compass / Cyan */
        case 'q':
            return 'c'; /* Copper / Red */
        case 's':
            return 'e'; /* material / Yellow */
        case 't':
            return 'b'; /* Diamond / Aqua */
        case 'u':
            return '8'; /* Netherite / Dark Gray */
        default:
            return 0;
    }
}

unsigned ui_text_format_prefix(char *destination, unsigned capacity, const char *source, unsigned end) {
    char color = 0;
    unsigned styles = 0;
    for (unsigned at = 0; at < end && source[at]; at++) {
        const auto first = static_cast<unsigned char>(source[at]);
        unsigned marker = first == 0x1e || first == 0xa7 ? 1u : 0u;
        if (first == 0xc2 && at + 1 < end && static_cast<unsigned char>(source[at + 1]) == 0xa7) {
            marker = 2;
        }
        if (!marker || marker >= end - at || !source[at + marker]) {
            continue;
        }
        const char code = ui_text_format_normalize_code(static_cast<unsigned char>(source[at + marker]));
        at += marker;
        if ((code >= '0' && code <= '9') || (code >= 'a' && code <= 'f')) {
            color = code;
        } else if (code >= 'l' && code <= 'o') {
            styles |= 1u << (code - 'l');
        } else if (code == 'r') {
            color = 0;
            styles = 0;
        }
    }
    unsigned written = 0;
    auto append = [&](char code) {
        if (written + 2 < capacity) {
            destination[written++] = 0x1e;
            destination[written++] = code;
        }
    };
    if (color) {
        append(color);
    }
    for (unsigned style = 0; style < 4; style++) {
        if (styles & (1u << style)) {
            append(static_cast<char>('l' + style));
        }
    }
    if (capacity) {
        destination[written] = 0;
    }
    return written;
}

void ui_text_format_copy(char *destination, unsigned capacity, const char *source) {
    unsigned read = 0;
    unsigned written = 0;
    if (!destination || !capacity) {
        return;
    }
    if (!source) {
        destination[0] = 0;
        return;
    }
    while (source[read] && written + 1u < capacity) {
        unsigned char first = static_cast<unsigned char>(source[read]);
        unsigned marker_bytes = 0;
        char code = 0;

        if (first == 0xA7u) {
            marker_bytes = 1u;
        } else if (first == 0xC2u && static_cast<unsigned char>(source[read + 1u]) == 0xA7u) {
            marker_bytes = 2u;
        }

        if (marker_bytes) {
            if (source[read + marker_bytes]) {
                code = ui_text_format_normalize_code(static_cast<unsigned char>(source[read + marker_bytes]));
            }
            if (code) {
                if (written + 2u >= capacity) {
                    break;
                }
                destination[written++] = 0x1e;
                destination[written++] = code;
                read += marker_bytes + 1u;
                continue;
            } else if (marker_bytes == 2u) {
                /* keep the UTF-8 section sign intact at the buffer boundary */
                if (written + 2u >= capacity) {
                    break;
                }
                destination[written++] = source[read++];
                destination[written++] = source[read++];
                continue;
            }
        }

        unsigned bytes = 1;
        if (first >= 0xC0u) {
            while (source[read + bytes] && (static_cast<unsigned char>(source[read + bytes]) & 0xC0u) == 0x80u) {
                bytes++;
            }
        }
        if (bytes >= capacity - written) {
            break;
        }
        for (unsigned index = 0; index < bytes; index++) {
            destination[written++] = source[read++];
        }
    }
    destination[written] = 0;
}
