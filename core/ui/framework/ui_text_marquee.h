#ifndef NUMC3DS_UI_TEXT_MARQUEE_H
#define NUMC3DS_UI_TEXT_MARQUEE_H

#include "ui_runtime.h"

enum { UI_MARQUEE_TEXT_CAPACITY = 160 };
struct UiTextMarquee {
    char text[UI_MARQUEE_TEXT_CAPACITY];
    float offset;
    int available;
    u32 started;
    bool cached;
};

/* uses native 0x1E formatting tokens and UTF-8, a shared start time can keep
 * related rows synchronized, Measurements are cached until prepare is called */
void ui_text_marquee_prepare(void *screen, UiTextMarquee *marquee, const char *text, int width, u32 started);
void ui_text_marquee_update(void *screen, UiTextMarquee *marquee, UiCachedText *visible, u32 now);
void ui_text_marquee_update_font(void *font, UiTextMarquee *marquee, UiCachedText *visible, u32 now);

#endif
