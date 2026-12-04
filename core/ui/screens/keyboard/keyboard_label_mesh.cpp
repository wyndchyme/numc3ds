#include "ui/framework/ui_resource_views.h"
#include "../../../seams.h"
#include "keyboard_label_mesh.h"
#include "keyboard_font.h"
#include "ui_widgets.h"
#include "ui_text_style.h"
#include "internal.h"
#include "../../../../shared/keyboard/keyboard_presentation.h"
#include "../../../../shared/keyboard/keyboard_layout.h"
#include "../../../render/texture_views.h"

constinit static UiMeshCache mesh{};
constinit static UiMeshCache fallback_mesh{};
constinit static u32 texture[13]{};
constinit static void *font{};
constinit static int texture_ready{};

/* use the same UTF-8 decoder as the game font renderer */
static unsigned label_codepoint(const char *text, unsigned remaining, u32 *codepoint) {
    if (static_cast<u8>(text[0]) < 0x80u) {
        *codepoint = static_cast<u8>(text[0]);
        return 1;
    }

    int consumed = (reinterpret_cast<int (*)(const char *, int, u32 *)>(SEAM_utf8_decode_char))(
        text, static_cast<int>(remaining), codepoint);
    return consumed > 0 && static_cast<unsigned>(consumed) <= remaining ? static_cast<unsigned>(consumed) : 0;
}

void keyboard_label_mesh_reset() {
    ui_mesh_cache_reset(&mesh);
    ui_mesh_cache_reset(&fallback_mesh);
    if (texture_ready) {
        (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
    }
    zero(texture, sizeof(texture));
    texture_ready = 0;
    font = nullptr;
}

void keyboard_label_mesh_build(void *screen, void **buttons, unsigned count, unsigned page) {
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);
    keyboard_label_mesh_reset();
    font = ui_screen_font(screen);
    if (!font || !keyboard_font_prepare(screen)) {
        return;
    }
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(
        texture, (static_cast<UiFontView *>(font))->texture_group,
        static_cast<u8 *>((static_cast<UiFontView *>(font))->texture_location), 0);
    texture_ready = 1;
    void *image = (reinterpret_cast<void *(*)(void *)>(SEAM_TexturePtr_get))(texture);
    if (!image) {
        return;
    }
    float tw = static_cast<float>((static_cast<const TextureDescriptionView *>(image))->width);
    float th = static_cast<float>((static_cast<const TextureDescriptionView *>(image))->height);
    if (tw <= 0 || th <= 0) {
        return;
    }
    for (unsigned pass = 0; pass < 2; pass++) {
        keyboard_font_dimensions(pass, &tw, &th);
        (reinterpret_cast<TessellatorBeginFn>(SEAM_Tessellator_beginMaxVertices))(tess, 8192);
        (reinterpret_cast<void (*)(void *, const Color *)>(SEAM_Tessellator_color))(tess, &ui_reference_text_color);
        for (unsigned i = 0; i < count; i++) {
            UiButtonView *button = static_cast<UiButtonView *>(buttons[i]);
            int pen = 0;
            if (!button || !button->element.visible) {
                continue;
            }
            const char *label = ui_button_label(button);
            if (!label || !label[0]) {
                continue;
            }
            unsigned int label_length = text_len(label);

            int label_x, label_y;
            keyboard_font_label_origin(screen, label, button->element.x, button->element.y, button->element.width,
                                       button->element.height, &label_x, &label_y);
            float origin_x = static_cast<float>(label_x + ((page == 10 || page == 16) && button->id == 310 ? 4 : 0));
            float origin_y =
                static_cast<float>(label_y + KEYBOARD_FONT_BASELINE + keyboard_layout_label_offset_y(label));
            pen = 0;
            for (unsigned j = 0; j < label_length;) {
                u32 codepoint;
                unsigned consumed = label_codepoint(label + j, label_length - j, &codepoint);
                TessellatorVertexUvFn vertex = reinterpret_cast<TessellatorVertexUvFn>(SEAM_Tessellator_vertexUVFloats);

                if (!consumed) {
                    j++;
                    continue;
                }
                j += consumed;
                int layer;
                const int *g = keyboard_font_glyph(codepoint, &layer);
                if (!g) {
                    continue;
                }
                float x = origin_x + static_cast<float>(pen + g[4]);
                float y = origin_y + static_cast<float>(g[5]);
                float u = static_cast<float>(g[0]) / tw;
                float v = static_cast<float>(g[1]) / th;
                float u2 = static_cast<float>(g[0] + g[2]) / tw;
                float v2 = static_cast<float>(g[1] + g[3]) / th;
                if (static_cast<unsigned>(layer) == pass && g[2] && g[3]) {
                    vertex(tess, x, y + static_cast<float>(g[3]), 0, u, v2);
                    vertex(tess, x + static_cast<float>(g[2]), y + static_cast<float>(g[3]), 0, u2, v2);
                    vertex(tess, x + static_cast<float>(g[2]), y, 0, u2, v);
                    vertex(tess, x, y, 0, u, v);
                }
                pen += g[6];
            }
        }
        UiMeshCache *target = pass ? &fallback_mesh : &mesh;
        (reinterpret_cast<TessellatorEndFn>(SEAM_Tessellator_end))(target->words, tess, nullptr, 0);
        target->ready = 1;
    }
}

void keyboard_label_mesh_draw(const Color *) {
    static constexpr Color white = {1, 1, 1, 1};
    if (!mesh.ready || !font) {
        return;
    }
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), &white);
    (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(mesh.words, keyboard_font_material(),
                                                                       keyboard_font_texture(0), 0, 0);
    if (fallback_mesh.ready && keyboard_font_texture(1)) {
        (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(
            fallback_mesh.words, keyboard_font_material(), keyboard_font_texture(1), 0, 0);
    }
}
