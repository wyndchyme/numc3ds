#include "ui_text_shadow.h"
#include "ui_pack_colors.h"
#include "hook_manager.h"
#include "seams.h"

namespace {
using FontDraw = void (*)(void *, const void *, const Color *, int, float, float, int, void *, int);
constinit NuMC3DS_Hook font_draw{};
constinit NuMC3DS_Hook shader_color{};
constinit const Color *drawing_shadow{};

void on_shader_color(void *shader, const Color *color) {
    if (drawing_shadow && shader == reinterpret_cast<void *>(SEAM_FontShaderColorGlobal)) {
        color = drawing_shadow;
    }
    reinterpret_cast<GuiShaderColorFn>(shader_color.trampoline)(shader, color);
}

void on_font_draw(void *font, const void *text, const Color *color, int style, float x, float y, int literal,
                  void *material, int cursor) {
    const Color *override = style == 1 || style == 2 ? ui_pack_shadow_color() : nullptr;
    if (override && override->a <= 0.0f) {
        return;
    }
    const Color *previous = drawing_shadow;
    drawing_shadow = override;
    reinterpret_cast<FontDraw>(font_draw.trampoline)(font, text, color, override ? 1 : style, x, y, literal, material,
                                                     cursor);
    drawing_shadow = previous;
}
}  // namespace

int ui_text_shadow_install() {
    int result = hook_install_layer_pair(&font_draw, SEAM_Font_draw, on_font_draw, 0xE92D4FFFu, 0xE1A04002u);
    return result ? result
                  : hook_install_layer_pair(&shader_color, SEAM_GuiComponent_setShaderColor, on_shader_color,
                                            0xEC910A04u, 0xE3A01001u);
}
