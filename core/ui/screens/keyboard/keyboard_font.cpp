#include "ui/framework/ui_resource_views.h"
#include "keyboard_font.h"
#include "ui/text/font_fallback.h"
#include "../../../../shared/keyboard/keyboard_editor.h"
#include "internal.h"
#include "render/map/map_transform.h"
#include "../../../../shared/keyboard/keyboard_presentation.h"
#include "../../../render/texture_views.h"
constinit static void *current_font{};
constinit static void *fallback{};
constinit static u32 textures[2][13]{};
constinit static unsigned texture_ready{}, font_generation{};
struct FontRun {
    UiMeshCache mesh[2];
    char text[512];
    unsigned stamp;
    Color color;
};
constinit static FontRun runs[32]{};
constinit static unsigned clock{};
void keyboard_font_label_origin(void *screen, const char *text, int x, int y, int width, int height, int *text_x,
                                int *text_y) {
    KeyboardLabelMetrics metrics;
    keyboard_label_reset(&metrics);
    if (keyboard_font_prepare(screen)) {
        while (*text) {
            unsigned consumed;
            unsigned code = keyboard_utf8_decode(text, &consumed);
            if (!consumed) {
                break;
            }
            text += consumed;
            int layer;
            const int *g = keyboard_font_glyph(code, &layer);
            if (g) {
                keyboard_label_feed(&metrics, g[6], g[4], g[5], g[2], g[3]);
            }
        }
    }
    *text_x = keyboard_label_x(&metrics, x, width);
    *text_y = keyboard_label_y(&metrics, y, height);
}
void keyboard_font_reset() {
    for (unsigned i = 0; i < 32; i++) {
        for (unsigned j = 0; j < 2; j++) {
            ui_mesh_cache_reset(&runs[i].mesh[j]);
        }
        runs[i].text[0] = 0;
        runs[i].stamp = 0;
    }
    fallback = nullptr;
    for (unsigned layer = 0; layer < 2; layer++) {
        if (texture_ready & (1u << layer)) {
            (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(textures[layer]);
        }
    }
    zero(textures, sizeof(textures));
    texture_ready = 0;
    current_font = nullptr;
}
int keyboard_font_prepare(void *screen) {
    void *font = ui_screen_font(screen);
    if (!font) {
        return 0;
    }
    if (current_font != font || font_generation != font_fallback_generation()) {
        keyboard_font_reset();
        current_font = font;
        font_generation = font_fallback_generation();
        (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(
            textures[0], (static_cast<UiFontView *>(font))->texture_group,
            static_cast<u8 *>((static_cast<UiFontView *>(font))->texture_location), 0);
        texture_ready = 1;
    }
    return 1;
}
const int *keyboard_font_glyph(unsigned code, int *layer) {
    if (!current_font) {
        return nullptr;
    }
    void *owner;
    const int *glyph = font_fallback_glyph(current_font, code, &owner);
    if (glyph) {
        *layer = owner != current_font;
        if (*layer) {
            fallback = owner;
        }
        return glyph;
    }
    if (code != '?') {
        return keyboard_font_glyph('?', layer);
    }
    return nullptr;
}
void *keyboard_font_texture(unsigned layer) {
    if (layer > 1 || (layer && !fallback)) {
        return nullptr;
    }
    if (!(texture_ready & (1u << layer))) {
        void *font = layer ? fallback : current_font;
        (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(
            textures[layer], (static_cast<UiFontView *>(font))->texture_group,
            static_cast<u8 *>((static_cast<UiFontView *>(font))->texture_location), 0);
        texture_ready |= 1u << layer;
    }
    return textures[layer];
}
void *keyboard_font_material() {
    return current_font ? &static_cast<UiFontView *>(current_font)->material : nullptr;
}
void keyboard_font_dimensions(unsigned layer, float *width, float *height) {
    void *ref = keyboard_font_texture(layer);
    void *image = ref ? (reinterpret_cast<void *(*)(void *)>(SEAM_TexturePtr_get))(ref) : nullptr;
    *width = image ? static_cast<float>((static_cast<const TextureDescriptionView *>(image))->width) : 1024;
    *height = image ? static_cast<float>((static_cast<const TextureDescriptionView *>(image))->height) : 1024;
}
int keyboard_font_needs_fallback(void *screen, const char *text) {
    if (!keyboard_font_prepare(screen)) {
        return 0;
    }
    while (*text) {
        unsigned n;
        unsigned cp = keyboard_utf8_decode(text, &n);
        if (!n) {
            break;
        }
        text += n;
        int layer = 0;
        keyboard_font_glyph(cp, &layer);
        if (layer) {
            return 1;
        }
    }
    return 0;
}
int keyboard_font_width(void *screen, const char *text) {
    if (!keyboard_font_prepare(screen)) {
        return ui_text_width(screen, text);
    }
    int pen = 0;
    int largest = 0;
    int bold = 0;
    while (*text) {
        unsigned n;
        unsigned cp = keyboard_utf8_decode(text, &n);
        if (!n) {
            break;
        }
        text += n;
        if (cp == 0xa7 && *text) {
            char format = *text++;
            if (format == 'l') {
                bold = 1;
            } else if (format == 'r' || (format >= '0' && format <= 'f')) {
                bold = 0;
            }
            continue;
        }
        if (cp == '\n') {
            if (pen > largest) {
                largest = pen;
            }
            pen = 0;
            continue;
        }
        int layer;
        const int *g = keyboard_font_glyph(cp, &layer);
        if (g) {
            pen += g[6] + bold;
        }
    }
    return pen > largest ? pen : largest;
}
static void color_code(char code, Color *color, const Color *initial) {
    int n;
    if (code >= '0' && code <= '9') {
        n = code - '0';
    } else {
        if (code >= 'a' && code <= 'f') {
            n = code - 'a' + 10;
        } else {
            n = -1;
        }
    }
    if (code == 'r') {
        *color = *initial;
        return;
    }
    if (n < 0) {
        return;
    }
    float base = (n & 8) ? 85 / 255.f : 0;
    color->r = ((n & 4) ? 170 / 255.f : 0) + base;
    color->g = ((n & 2) ? 170 / 255.f : 0) + base;
    color->b = ((n & 1) ? 170 / 255.f : 0) + base;
    if (n == 6) {
        color->g += 85 / 255.f;
    }
}
static void build(FontRun *run, const char *text, const Color *initial) {
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);
    for (unsigned pass = 0; pass < 2; pass++) {
        ui_mesh_cache_reset(&run->mesh[pass]);
        float tw, th;
        keyboard_font_dimensions(pass, &tw, &th);
        (reinterpret_cast<TessellatorBeginFn>(SEAM_Tessellator_beginMaxVertices))(tess, 4096);
        Color color = *initial;
        int pen = 0;
        int line = 0;
        int bold = 0;
        const char *cursor = text;
        while (*cursor) {
            unsigned n;
            unsigned cp = keyboard_utf8_decode(cursor, &n);
            if (!n) {
                break;
            }
            cursor += n;
            if (cp == 0xa7 && *cursor) {
                char format = *cursor++;
                color_code(format, &color, initial);
                if (format == 'l') {
                    bold = 1;
                } else if (format == 'r' || (format >= '0' && format <= 'f')) {
                    bold = 0;
                }
                continue;
            }
            if (cp == '\n') {
                line += 18;
                pen = 0;
                continue;
            }
            int layer;
            const int *g = keyboard_font_glyph(cp, &layer);
            if (!g) {
                continue;
            }
            if (static_cast<unsigned>(layer) == pass && g[2] && g[3]) {
                (reinterpret_cast<void (*)(void *, const Color *)>(SEAM_Tessellator_color))(tess, &color);
                for (int repeat = 0; repeat <= bold; repeat++) {
                    float x = static_cast<float>(pen + g[4] + repeat), y = static_cast<float>(line + g[5] + 8),
                          u = g[0] / tw, v = g[1] / th, u2 = (g[0] + g[2]) / tw, v2 = (g[1] + g[3]) / th;
                    TessellatorVertexUvFn vertex =
                        reinterpret_cast<TessellatorVertexUvFn>(SEAM_Tessellator_vertexUVFloats);
                    vertex(tess, x, y + g[3], 0, u, v2);
                    vertex(tess, x + g[2], y + g[3], 0, u2, v2);
                    vertex(tess, x + g[2], y, 0, u2, v);
                    vertex(tess, x, y, 0, u, v);
                }
            }
            pen += g[6] + bold;
        }
        (reinterpret_cast<TessellatorEndFn>(SEAM_Tessellator_end))(run->mesh[pass].words, tess, nullptr, 0);
        run->mesh[pass].ready = 1;
    }
}
void keyboard_font_draw_scaled(void *screen, const char *text, float x, float y, float scale, const Color *color) {
    if (!text || !*text || !keyboard_font_prepare(screen)) {
        return;
    }
    /* vertex color and inline formatting belong to the cached glyph geometry */
    FontRun *run = nullptr;
    for (unsigned i = 0; i < 32; i++) {
        if (streq(runs[i].text, text) && runs[i].color.r == color->r && runs[i].color.g == color->g &&
            runs[i].color.b == color->b && runs[i].color.a == color->a) {
            run = &runs[i];
            break;
        }
    }
    if (!run) {
        run = &runs[0];
        for (unsigned i = 1; i < 32; i++) {
            if (runs[i].stamp < run->stamp) {
                run = &runs[i];
            }
        }
        copy_text(run->text, text, 511);
        run->color = *color;
        build(run, run->text, color);
    }
    run->stamp = ++clock;
    MapTransform transform;
    map_transform_push(&transform);
    map_transform_translate(&transform, x, y, 0);
    if (scale != 1.0f) {
        map_transform_scale(&transform, scale);
    }
    static constexpr Color plain = {1, 1, 1, 1};
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), &plain);
    for (unsigned pass = 0; pass < 2; pass++) {
        if (run->mesh[pass].ready && keyboard_font_texture(pass)) {
            (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(
                run->mesh[pass].words, keyboard_font_material(), keyboard_font_texture(pass), 0, 0);
        }
    }
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), &plain);
    map_transform_pop(&transform);
}

void keyboard_font_draw(void *screen, const char *text, int x, int y, const Color *color) {
    keyboard_font_draw_scaled(screen, text, static_cast<float>(x), static_cast<float>(y), 1.0f, color);
}
