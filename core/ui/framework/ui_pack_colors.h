#ifndef NUMC3DS_UI_PACK_COLORS_H
#define NUMC3DS_UI_PACK_COLORS_H

#include "ui_runtime.h"

enum class UiPackColor {
    Body,
    DarkBody,
    Title,
    Button,
    ButtonPressed,
    ButtonLocked,
    DarkButton,
    DarkButtonLocked,
    Count
};

const Color *ui_pack_color(UiPackColor role);
/* returns nullptr when the active packs leave text shadows at their native colors */
const Color *ui_pack_shadow_color();
void ui_pack_colors_reload(void *manager);

#endif
