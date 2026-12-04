#ifndef NUMC3DS_KEYBOARD_PRESENTATION_H
#define NUMC3DS_KEYBOARD_PRESENTATION_H

enum {
    KEYBOARD_INK_CHANNEL = 76,
    KEYBOARD_DISABLED_INK_CHANNEL = 128,
    KEYBOARD_CARET_CHANNEL = 51,
    KEYBOARD_FIELD_CHANNEL = 240,
    KEYBOARD_FONT_BASELINE = 8,
    KEYBOARD_FONT_LINE_HEIGHT = 16,
    KEYBOARD_FONT_ASCENT = 14,
    KEYBOARD_CHAT_BYTE_LIMIT = 120,
    KEYBOARD_CHAT_LAST_LINE_Y = 198
};

static inline int keyboard_candidate_y(int y, int height) {
    return y + (height - KEYBOARD_FONT_LINE_HEIGHT) / 2 + KEYBOARD_FONT_ASCENT - KEYBOARD_FONT_BASELINE;
}

struct KeyboardLabelMetrics {
    int pen, left, right, top, bottom, populated;
};

static inline void keyboard_label_reset(KeyboardLabelMetrics *m) {
    m->pen = m->left = m->right = m->top = m->bottom = m->populated = 0;
}
static inline void keyboard_label_feed(KeyboardLabelMetrics *m, int advance, int x, int y, int w, int h) {
    x += m->pen;
    if (w > 0 && h > 0) {
        if (!m->populated || x < m->left) {
            m->left = x;
        }
        if (!m->populated || x + w > m->right) {
            m->right = x + w;
        }
        if (!m->populated || y < m->top) {
            m->top = y;
        }
        if (!m->populated || y + h > m->bottom) {
            m->bottom = y + h;
        }
        m->populated = 1;
    }
    m->pen += advance;
}
static inline int keyboard_label_x(const KeyboardLabelMetrics *m, int x, int width) {
    return x + (width - (m->right - m->left)) / 2 - m->left;
}
static inline int keyboard_label_y(const KeyboardLabelMetrics *m, int y, int height) {
    return y + (height - (m->bottom - m->top)) / 2 - m->top - KEYBOARD_FONT_BASELINE;
}
#endif
