#include "ui/framework/ui_resource_views.h"
#include "ui_text_caret.h"
#include "ui_runtime.h"

enum {
    GLYPH_NODE_CODEPOINT = 0x10,
    GLYPH_NODE_METRICS = 0x14,
};

static const int *cursor_glyph(void *font) {
    u8 *header = static_cast<u8 *>((static_cast<UiFontView *>(font))->glyph_tree);
    if (!header) {
        return nullptr;
    }
    u8 *node = *reinterpret_cast<u8 **>(header + 4);
    u8 *candidate = header;
    while (node) {
        if (*reinterpret_cast<unsigned *>(node + GLYPH_NODE_CODEPOINT) < '|') {
            node = *reinterpret_cast<u8 **>(node + 12);
        } else {
            candidate = node;
            node = *reinterpret_cast<u8 **>(node + 8);
        }
    }
    return candidate != header && *reinterpret_cast<unsigned *>(candidate + GLYPH_NODE_CODEPOINT) == '|'
               ? reinterpret_cast<int *>(candidate + GLYPH_NODE_METRICS)
               : nullptr;
}

void ui_text_caret_draw(void *screen, int x, int y) {
    ui_text_caret_draw_font(screen, ui_screen_font(screen), x, y);
}

void ui_text_caret_draw_font(void *screen, void *font, int x, int y) {
    static constexpr Color green = {85.0f / 255.0f, 1.0f, 85.0f / 255.0f, 1.0f};
    ui_text_caret_draw_font_color(screen, font, x, y, &green);
}

void ui_text_caret_draw_color(void *screen, int x, int y, const Color *color) {
    ui_text_caret_draw_font_color(screen, ui_screen_font(screen), x, y, color);
}

void ui_text_caret_draw_font_color(void *screen, void *font, int x, int y, const Color *color) {
    if (!font) {
        return;
    }
    const int *glyph = cursor_glyph(font);
    if (!glyph) {
        return;
    }
    float scale;
    scale = (static_cast<UiFontView *>(font))->scale;
    /* native glyph vertices use offset_y + 8 before applying the font scale */
    int top = y + static_cast<int>(static_cast<float>(glyph[5] + 8) * scale);
    int bottom = y + static_cast<int>(static_cast<float>(glyph[5] + 8 + glyph[3]) * scale);
    if (bottom > top) {
        ui_fill(screen, x, top, x + 1, bottom, color);
    }
}
