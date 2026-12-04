#ifndef NUMC3DS_UI_READONLY_LIST_H
#define NUMC3DS_UI_READONLY_LIST_H

#include "ui_layout_math.h"
#include "rt.h"

struct UiReadonlyListItem {
    u8 identity[16];
    const char *label;
    const char *texture;
    int resource_type;
    UiRect icon;
    UiRect overlay;
};

struct UiReadonlyListSource {
    void *context;
    int (*refresh)(void *context, void *game, void *client);
    unsigned (*count)(void *context);
    void (*item)(void *context, unsigned index, UiReadonlyListItem *item);
    void (*release)(void *context);
};

struct UiReadonlyListAction {
    void *context;
    const char *(*label)(void *context);
    int (*enabled)(void *context);
    void (*pressed)(void *context, void *screen);
};

/* transfers the source context to the screen on success only */
int ui_readonly_list_show(void *parent, const char *title_key, const UiReadonlyListSource *source);
/* the optional footer action borrows its context until the source is released */
int ui_readonly_list_show_with_action(void *parent, const char *title_key, const UiReadonlyListSource *source,
                                      const UiReadonlyListAction *action);

#endif
