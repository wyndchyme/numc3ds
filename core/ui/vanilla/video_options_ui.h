#ifndef NUMC3DS_VIDEO_OPTIONS_UI_H
#define NUMC3DS_VIDEO_OPTIONS_UI_H

#include "ui_types.h"

/* the GUI Layout row goes right before before_row (Hide Hand), or last when it is missing */
int video_options_ui_build(void *screen, UiSharedVector *graphics, void *before_row);
void video_options_ui_destroy(void *screen);
void video_options_ui_before_select_category(void *screen, int category);
int video_options_ui_dispatch(void *screen, void *button);
/* rebuilds changed rows after input dispatch has returned */
void video_options_ui_relocalize();
int video_options_ui_update(void *screen);
void video_options_ui_draw_popup(void *screen, int x, int y, unsigned flags);

#endif
