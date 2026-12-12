#ifndef NUMC3DS_INVENTORY_SESSION_H
#define NUMC3DS_INVENTORY_SESSION_H
#include <3ds/types.h>

#include "ui_types.h"

struct InventoryNative;

void inventory_session_screen_ready(void *screen);
void inventory_session_touch_begin(void *screen, int raw_x, int raw_y);
int inventory_session_button(void *screen, const UiShared *button, int x, int y, int down);
int inventory_session_controller(void *client, int binding, int source, int pressed);
void inventory_session_refresh(void *screen);
void inventory_session_refresh(void *screen, int pressed_binding);
void inventory_session_before_pop(void *game, int count);
/* empties the carried stack without returning or dropping it. returns whether the screen has a session */
int inventory_session_discard_carried(void *screen);
void inventory_session_render(void *screen, u32 mask);
void inventory_session_frame(void *screen, u32 mask);
int inventory_session_owns_direction(void *screen, int source);
/* returns whether the session belongs to this screen. id can be INVENTORY_NO_SLOT */
int inventory_session_hover(void *screen, int *id);
/* the cursor position in screen (or two-screen virtual) coordinates and whether a stack is carried */
int inventory_session_pointer(void *screen, float *x, float *y, int *carrying);
int inventory_session_install();
int inventory_session_reserve(void *screen, u32 slots);
void inventory_session_cancel_gesture(void *screen);
UiButtonView *inventory_session_navigate(void *screen, UiButtonView *anchor, int direction, UiButtonView *next);
const InventoryNative *inventory_session_context(void *screen);

#endif
