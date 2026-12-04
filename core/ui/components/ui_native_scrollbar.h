#ifndef NUMC3DS_UI_NATIVE_SCROLLBAR_H
#define NUMC3DS_UI_NATIVE_SCROLLBAR_H

#include "ui_layout_math.h"

struct UiNativeScrollbar {
    void *pane;
    void *game;
    UiRect bounds;
    unsigned resource_epoch;
    int content_height;
    int viewport_height;
    int touch_down;
    int dragging;
    float grab_offset;
};

/* creates a stock ScrollingPane and uses its native styled scroll indicator */
int ui_native_scrollbar_prepare(UiNativeScrollbar *scrollbar, void *screen, UiRect bounds, int content_height,
                                int viewport_height);
int ui_native_scrollbar_touch(UiNativeScrollbar *scrollbar, int offset, int x, int y);
void ui_native_scrollbar_draw(UiNativeScrollbar *scrollbar, void *screen, int offset);
void ui_native_scrollbar_reset(UiNativeScrollbar *scrollbar);

#endif
