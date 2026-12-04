#ifndef NUMC3DS_UI_CONTROLLER_TIPS_H
#define NUMC3DS_UI_CONTROLLER_TIPS_H

enum {
    UI_CONTROLLER_BUTTON_SELECT = 0,
    UI_CONTROLLER_BUTTON_BACK = 1,
    UI_CONTROLLER_BUTTON_FIRST = 0,
    UI_CONTROLLER_BUTTON_LAST = 20,
    UI_CONTROLLER_TIP_MAX_COUNT = 8
};

struct UiControllerTip {
    int button_id;
    const char *localization_key;
};

/* uses the game's complete stock Select/Back controller-tip routine */
void ui_controller_tips_render_standard(void *screen, int show_select, int show_back);

/* renders localized prompts with native strip, glyph, and text metrics */
int ui_controller_tips_render(void *screen, const UiControllerTip *tips, unsigned tip_count);
void ui_controller_glyph_render(void *render_context, int glyph, int x, int y);

#endif
