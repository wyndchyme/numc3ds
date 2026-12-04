#include "ui/framework/ui_types.h"
#include "ui_scrolling_pane.h"
#include "ui_runtime.h"

enum {
    PANE_ROW_COUNT = 0x94,
    PANE_ROW_HEIGHT = 0x48,
};

static int scroll_range(const void *pane) {
    const u8 *bytes = static_cast<const u8 *>(pane);
    return *reinterpret_cast<const int *>(bytes + PANE_ROW_COUNT) *
               *reinterpret_cast<const int *>(bytes + PANE_ROW_HEIGHT) -
           static_cast<const UiScrollingPaneView *>(pane)->viewport_height;
}

void ui_scrolling_pane_set_offset(void *pane, float offset) {
    if (!pane) {
        return;
    }
    int range = scroll_range(pane);
    float position = range > 0 ? -offset / static_cast<float>(range) : 0.f;
    if (position < 0.f) {
        position = 0.f;
    } else if (position > 1.f) {
        position = 1.f;
    }
    ui_scrolling_pane_set_scroll_t(pane, position);
}

void *ui_scrolling_pane_get_scroll_bar(void *pane) {
    return pane ? reinterpret_cast<void *>(&(static_cast<UiScrollingPaneView *>(pane))->scroll_bar) : nullptr;
}

void ui_scrolling_pane_set_scroll_t(void *pane, float position) {
    if (pane) {
        (reinterpret_cast<void (*)(void *, float)>(SEAM_ScrollingPane_setScrollT))(pane, position);
    }
}

float ui_scrolling_pane_get_scroll_t(const void *pane) {
    if (!pane) {
        return 0.f;
    }
    /* ScrollingPane::calculateAndSetCurrentMouseScrollT (00241440) */
    int range = scroll_range(pane);
    float position = range > 0 ? -ui_scrolling_pane_get_offset(pane) / static_cast<float>(range) : 0.f;
    if (position < 0.f) {
        return 0.f;
    } else {
        if (position > 1.f) {
            return 1.f;
        } else {
            return position;
        }
    }
}

float ui_scrolling_pane_get_offset(const void *pane) {
    return pane ? (static_cast<const UiScrollingPaneView *>(pane))->content_offset : 0.0f;
}

void ui_scrolling_pane_snap_to_bounds(void *pane) {
    if (pane) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_ScrollingPane_snapContentOffsetToBounds))(pane, 1);
    }
}

void ui_scrolling_pane_advance_animation(void *pane) {
    if (pane) {
        (reinterpret_cast<void (*)(void *)>(SEAM_ScrollingPane_advanceAnimation))(pane);
    }
}

void *ui_scrolling_container_get_pane(void *container) {
    return container ? (static_cast<UiContainerView *>(container))->scrolling_pane : nullptr;
}

void ui_scrolling_container_relayout(void *, void *container) {
    if (container) {
        (reinterpret_cast<void (*)(void *)>(SEAM_ScrollGuiElementContainer_rebuildLayout))(container);
    }
}

void ui_scroll_bar_set_screen(void *scroll_bar, int screen_mask) {
    if (scroll_bar) {
        (static_cast<UiElementView *>(scroll_bar))->screen_mask = screen_mask;
    }
}
