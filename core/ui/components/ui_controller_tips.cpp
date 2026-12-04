#include "ui_controller_tips.h"

#include "seams.h"
#include "ui_controls.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"

enum { CONTROLLER_TIP_GLYPH_AND_GAP_WIDTH = 17, CONTROLLER_TIP_BASELINE_FROM_BOTTOM = 16, CONTROLLER_TIP_SPACING = 8 };

using NativeRenderStandardTips = void (*)(void *screen, int show_select, int show_back);
using NativeRenderButtonTip = void (*)(void *render_context, int x, int y, int button_id, const void *localization_key);

static int controller_tip_is_valid(const UiControllerTip *tip) {
    if (!tip || !tip->localization_key || !tip->localization_key[0]) {
        return 0;
    }

    return tip->button_id >= UI_CONTROLLER_BUTTON_FIRST && tip->button_id <= UI_CONTROLLER_BUTTON_LAST;
}

static int controller_tip_measure(void *font, const char *localization_key) {
    u32 key_string = 0;
    u32 localized_string = 0;

    ui_seam_string_init(&key_string, localization_key);
    (reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get))(&localized_string, &key_string, nullptr);

    int text_width = ui_seam_text_width(font, &localized_string, 1.0f);

    if (localized_string) {
        ui_seam_string_destroy(&localized_string);
    }
    ui_seam_string_destroy(&key_string);

    return text_width + CONTROLLER_TIP_GLYPH_AND_GAP_WIDTH;
}

static void controller_tip_render(void *render_context, int x, int y, const UiControllerTip *tip) {
    u32 key_string = 0;

    ui_seam_string_init(&key_string, tip->localization_key);
    (reinterpret_cast<NativeRenderButtonTip>(SEAM_Screen_renderButtonTip))(render_context, x, y, tip->button_id,
                                                                           &key_string);
    ui_seam_string_destroy(&key_string);
}

void ui_controller_glyph_render(void *context, int glyph, int x, int y) {
    int rect[6] = {};
    if (!context || glyph < UI_CONTROLLER_BUTTON_FIRST || glyph > UI_CONTROLLER_BUTTON_LAST) {
        return;
    }
    (reinterpret_cast<void (*)(void *, int, int *)>(SEAM_Screen_getButtonGlyphRect))(context, glyph, rect);
    if (glyph == 12 || glyph == 13) {
        /* START/SELECT artwork includes its top border at atlas row 227 */
        rect[1] += 3;
        rect[3] -= 3;
        rect[5] -= 3;
        y += 3;
    }
    (reinterpret_cast<void (*)(void *, unsigned, int, int, int, int, int, int, int, int, int)>(
        SEAM_Screen_blitButtonGlyph))(context, SEAM_ControllerGlyphTextureHash, x, y, rect[0], rect[1], rect[2],
                                      rect[3], rect[4], rect[5], 0);
}

void ui_controller_tips_render_standard(void *screen, int show_select, int show_back) {
    if (!screen) {
        return;
    }

    (reinterpret_cast<NativeRenderStandardTips>(SEAM_Screen_renderButtonTips))(screen, show_select != 0,
                                                                               show_back != 0);
}

int ui_controller_tips_render(void *screen, const UiControllerTip *tips, unsigned tip_count) {
    int tip_widths[UI_CONTROLLER_TIP_MAX_COUNT];
    int total_width = 0;

    if (!screen || !tips || tip_count == 0 || tip_count > UI_CONTROLLER_TIP_MAX_COUNT) {
        return 0;
    }

    UiScreenView *screen_view = static_cast<UiScreenView *>(screen);
    void *font = ui_screen_font(screen);
    if (!font || !screen_view->render_context) {
        return 0;
    }

    for (unsigned index = 0; index < tip_count; index++) {
        if (!controller_tip_is_valid(&tips[index])) {
            return 0;
        }

        tip_widths[index] = controller_tip_measure(font, tips[index].localization_key);
        total_width += tip_widths[index];
    }

    /* calling the stock routine with no prompts draws its exact native strip */
    ui_controller_tips_render_standard(screen, 0, 0);

    total_width += (static_cast<int>(tip_count) - 1) * CONTROLLER_TIP_SPACING;
    int x = (UI_SCREEN_TOP_WIDTH - total_width) / 2;
    int y = static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(CONTROLLER_TIP_BASELINE_FROM_BOTTOM);

    for (unsigned index = 0; index < tip_count; index++) {
        controller_tip_render(screen_view->render_context, x, y, &tips[index]);
        x += tip_widths[index] + CONTROLLER_TIP_SPACING;
    }

    return 1;
}
