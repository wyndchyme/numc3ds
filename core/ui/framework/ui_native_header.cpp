#include "game_views.h"
#include "../../seams.h"
#include "internal.h"
#include "ui_form_style.h"

void ui_form_header_reset(UiFormHeader *header) {
    if (header->layer) {
        release_obj(header->layer);
    }
    header->layer = nullptr;
}
void ui_form_header_styled(void *screen, int width, UiCachedText *title, UiFormHeader *header,
                           const UiFormStyle *style) {
    using CreateFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void **, void *, const int *, int, int, float, float);
    using DrawFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, float, float);
    if (!header->layer) {
        u32 factory[9];
        int rect[4] = {80, 200, 8, 8};
        zero(factory, sizeof(factory));
        (reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_NinePatchFactory_ctor))(
            factory, (static_cast<MinecraftGameView *>(ui_screen_game(screen)))->textures,
            reinterpret_cast<void *>(SEAM_WorldSwitch_trackResource));
        (reinterpret_cast<CreateFn>(SEAM_NinePatchFactory_createSymmetrical))(
            &header->layer, factory, rect, 3, 3, static_cast<float>(width), static_cast<float>(style->header_height));
    }
    if (header->layer) {
        (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(header->layer, static_cast<float>(width),
                                                                            static_cast<float>(style->header_height));
        (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
            reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<void *>(SEAM_UiWhiteColor));
        (reinterpret_cast<DrawFn>(SEAM_NinePatchLayer_draw))(header->layer,
                                                             reinterpret_cast<void *>(SEAM_UiTessellator), 0, 0);
    }
    if (style->header_background.a > 0.f) {
        ui_fill(screen, 3, 3, width - 3, style->header_height - 3, &style->header_background);
    }
    ui_cached_text_draw(screen, title, style->header_left_aligned ? style->margin : (width - title->width) / 2,
                        (style->header_height - 6) / 2, 1, &style->header_text);
}

void ui_form_header(void *screen, int width, UiCachedText *title, UiFormHeader *header) {
    ui_form_header_styled(screen, width, title, header, &ui_form_style_standard);
}
