#ifndef NUMC3DS_UI_SCREEN_VTABLES_H
#define NUMC3DS_UI_SCREEN_VTABLES_H

#include "ui_widgets.h"

enum ScreenVtableIndex {
    SCREEN_VTBL_CLOSED = 9,
    SCREEN_VTBL_ON_BACK = 30,
    SCREEN_VTBL_TRANSFORM_TOUCH = 66,
    SCREEN_VTBL_RENDER = 68,
    SCREEN_VTBL_SETUP = 69,
    SCREEN_VTBL_RENDER_BACKGROUND = 75,
    SCREEN_VTBL_HANDLE_MAPPED_DOWN = 81,
    SCREEN_VTBL_HANDLE_MAPPED = 82,
    SCREEN_VTBL_BUTTON_PRESSED = 89,
    SCREEN_VTBL_POINTER_RELEASE = 90,
    SCREEN_VTBL_TOUCH_DOWN = 97,
    SCREEN_VTBL_TOUCH_RELEASE = 98,
    SCREEN_VTBL_NAVIGATE_DIR1 = 99,
    SCREEN_VTBL_NAVIGATE_DIR2 = 100,
    SCREEN_VTBL_NAVIGATE_NEXT = 101,
    SCREEN_VTBL_NAVIGATE_PREV = 102,
    SCREEN_VTBL_TICK = 103
};

struct UiCustomScreenHooks {
    void (*setup)(void *screen);
    void (*render)(void *screen, int touch_x, int touch_y, int mask, float tick);
    void (*press)(void *screen, void *button){};
    int (*on_back)(void *screen, int reason);
    void (*closed)(void *screen);
    void (*mapped)(void *screen, int button, int event); /* native button-up dispatch */
    void (*move)(void *screen, int source, int direction);
    void (*next)(void *screen);
    void (*previous)(void *screen);
    void (*owner_press)(void *owner, void *button){};
    void (*created)(void *screen){};
    void (*touch_down)(void *screen, int x, int y);
    void (*touch_release)(void *screen, int x, int y);
    void (*mapped_down)(void *screen, int button, int event){};
};

void *ui_screen_vtables_create(void *screen, void *owner_press);
void ui_screen_vtables_destroy(void *vtables);
void ui_screen_vtables_apply(void *screen, void *vtables);

int ui_custom_screen_push(void *game, void *client, void **vtable_cache, const UiCustomScreenHooks *hooks,
                          UiShared *held_screen);
void ui_screen_close(void *screen);

#endif
