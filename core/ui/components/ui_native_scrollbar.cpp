#include "../../resource_lifecycle.h"
#include "ui_native_scrollbar.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "state.h"

enum {
    PANE_VTBL_DELETE = 1,
};

enum {
    NATIVE_PANE_BYTES = 0x2D8,
    NATIVE_INDICATOR_OFFSET = 0x1EC,
    NATIVE_INDICATOR_RATIO_OFFSET = 0x10,
    NATIVE_INDICATOR_SCREEN_OFFSET = 0x29,
    NATIVE_INDICATOR_THUMB_OFFSET = 0x40,
    NATIVE_INDICATOR_TRACK_OFFSET = 0x48,
    NATIVE_INDICATOR_RECT_TOP_OFFSET = 0x38,
    NATIVE_INDICATOR_RECT_BOTTOM_OFFSET = 0x3C,
    NATIVE_STYLED_VERTICAL_FLAGS = 0x1A01
};

using NativePaneCtor = void *(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, unsigned, const UiRect *,
                                                                   const UiRect *, int, int, const UiRect *, float);
using NativeIndicatorLayout = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, const UiRect *, int, float);
using NativeIndicatorRender = void (*)(void *, void *, int);

void ui_native_scrollbar_reset(UiNativeScrollbar *scrollbar) {
    if (scrollbar->pane) {
        /* the native deleting destructor releases the pane's shared indicator
           records, nine-patches, and vectors before freeing its native heap block */
        void **vtable = *static_cast<void ***>(scrollbar->pane);
        (reinterpret_cast<void (*)(void *)>(vtable[PANE_VTBL_DELETE]))(scrollbar->pane);
    }
    zero(scrollbar, sizeof(*scrollbar));
}

int ui_native_scrollbar_prepare(UiNativeScrollbar *scrollbar, void *screen, UiRect bounds, int content_height,
                                int viewport_height) {
    UiRect cell = {0, 0, 1, 1};
    UiRect empty = {0, 0, 0, 0};
    void *game = ui_screen_game(screen);
    if (!game || bounds.width <= 0 || bounds.height <= 0 || viewport_height <= 0 || content_height < 0) {
        return 0;
    }
    if (!scrollbar->pane || scrollbar->game != game || scrollbar->resource_epoch != resource_lifecycle_epoch() ||
        scrollbar->bounds.x != bounds.x || scrollbar->bounds.y != bounds.y || scrollbar->bounds.width != bounds.width ||
        scrollbar->bounds.height != bounds.height) {
        /* native layers cache their size, content changes only affect the indicator ratio, but geometry and resource
           changes need new layers */
        ui_native_scrollbar_reset(scrollbar);
        void *memory = ui_seam_heap_alloc(NATIVE_PANE_BYTES);
        if (!memory) {
            return 0;
        }
        scrollbar->pane = (reinterpret_cast<NativePaneCtor>(SEAM_ScrollingPane_ctor))(
            memory, game, NATIVE_STYLED_VERTICAL_FLAGS, &bounds, &cell, 1, 2, &empty, 1.0f);
        scrollbar->bounds = bounds;
        scrollbar->game = game;
        scrollbar->resource_epoch = resource_lifecycle_epoch();
    }
    scrollbar->content_height = content_height;
    scrollbar->viewport_height = viewport_height;
    u8 *indicator = static_cast<u8 *>(scrollbar->pane) + NATIVE_INDICATOR_OFFSET;
    float ratio = content_height > viewport_height
                      ? static_cast<float>(viewport_height) / static_cast<float>(content_height)
                      : 1.0f;
    /* ScrollGuiElementContainer_render clamps its native thumb ratio to [0.1, 1]
       (MC3DS 1.9.19 literals at 0x0042BED0 and 0x0042BECC) */
    if (ratio < 0.1f) {
        ratio = 0.1f;
    }
    *reinterpret_cast<float *>(indicator + NATIVE_INDICATOR_RATIO_OFFSET) = ratio;
    indicator[NATIVE_INDICATOR_SCREEN_OFFSET] = 2;
    return 1;
}

static void layout_indicator(UiNativeScrollbar *scrollbar, int offset) {
    int maximum = scrollbar->content_height - scrollbar->viewport_height;
    offset = ui_scroll_clamp(offset, scrollbar->content_height, scrollbar->viewport_height);
    float fraction = maximum > 0 ? static_cast<float>(offset) / static_cast<float>(maximum) : 0.0f;
    /* native layout centers the track on the supplied rectangle's right edge */
    UiRect native_bounds = scrollbar->bounds;
    native_bounds.width /= 2;
    (reinterpret_cast<NativeIndicatorLayout>(SEAM_ScrollIndicator_layout))(
        static_cast<u8 *>(scrollbar->pane) + NATIVE_INDICATOR_OFFSET, &native_bounds, scrollbar->bounds.width,
        fraction);
}

int ui_native_scrollbar_touch(UiNativeScrollbar *scrollbar, int offset, int x, int y) {
    int touching = x >= 0 && y >= 0;
    int maximum = scrollbar->content_height - scrollbar->viewport_height;
    if (!scrollbar->pane) {
        return offset;
    }
    layout_indicator(scrollbar, offset);
    u8 *indicator = static_cast<u8 *>(scrollbar->pane) + NATIVE_INDICATOR_OFFSET;
    UiShared *thumb = reinterpret_cast<UiShared *>(indicator + NATIVE_INDICATOR_THUMB_OFFSET);
    UiShared *track = reinterpret_cast<UiShared *>(indicator + NATIVE_INDICATOR_TRACK_OFFSET);
    float top = *reinterpret_cast<float *>(static_cast<u8 *>(thumb->object) + NATIVE_INDICATOR_RECT_TOP_OFFSET);
    float bottom = *reinterpret_cast<float *>(static_cast<u8 *>(thumb->object) + NATIVE_INDICATOR_RECT_BOTTOM_OFFSET);
    float thumb_height = bottom - top;
    float track_top = *reinterpret_cast<float *>(static_cast<u8 *>(track->object) + NATIVE_INDICATOR_RECT_TOP_OFFSET);
    float track_bottom =
        *reinterpret_cast<float *>(static_cast<u8 *>(track->object) + NATIVE_INDICATOR_RECT_BOTTOM_OFFSET);
    if (touching && !scrollbar->touch_down) {
        scrollbar->dragging = maximum > 0 && ui_rect_contains(scrollbar->bounds, x, y);
        scrollbar->grab_offset = y >= top && y < bottom ? y - top : thumb_height / 2;
    }
    if (touching && scrollbar->dragging) {
        /* native thumb coordinates are fractional, rounding each edge to an
           integer can erase a small travel range at one end of the track */
        float travel = track_bottom - track_top - thumb_height;
        if (travel > 0.0f) {
            float position = y - track_top - scrollbar->grab_offset;
            if (position <= 0.0f) {
                offset = 0;
            } else if (position >= travel) {
                offset = maximum;
            } else {
                offset = static_cast<int>(static_cast<float>(maximum) * (position / travel));
            }
        }
    }
    if (!touching) {
        scrollbar->dragging = 0;
    }
    scrollbar->touch_down = touching;
    return ui_scroll_clamp(offset, scrollbar->content_height, scrollbar->viewport_height);
}

void ui_native_scrollbar_draw(UiNativeScrollbar *scrollbar, void *screen, int offset) {
    if (!scrollbar->pane) {
        return;
    }
    layout_indicator(scrollbar, offset);
    (reinterpret_cast<NativeIndicatorRender>(SEAM_ScrollIndicator_render))(
        static_cast<u8 *>(scrollbar->pane) + NATIVE_INDICATOR_OFFSET, ui_screen_game(screen), 1);
}
