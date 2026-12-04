#ifndef NUMC3DS_UI_SCROLLING_PANE_H
#define NUMC3DS_UI_SCROLLING_PANE_H

#include "ui_types.h"

void *ui_scrolling_pane_get_scroll_bar(void *pane);

/* normalized scroll position: 0 at the top, 1 at the bottom */
void ui_scrolling_pane_set_scroll_t(void *pane, float position);
float ui_scrolling_pane_get_scroll_t(const void *pane);

float ui_scrolling_pane_get_offset(const void *pane);
void ui_scrolling_pane_set_offset(void *pane, float offset);

void ui_scrolling_pane_snap_to_bounds(void *pane);

void ui_scrolling_pane_advance_animation(void *pane);

/* the pane pointer lives at +0x7C in scroll containers and OptionGrid */
void *ui_scrolling_container_get_pane(void *container);

void ui_scrolling_container_relayout(void *screen, void *container);

/* screen_mask: 1 top, 2 bottom, 3 both */
void ui_scroll_bar_set_screen(void *scroll_bar, int screen_mask);

#endif
