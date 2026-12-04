#ifndef NUMC3DS_INVENTORY_FOCUS_H
#define NUMC3DS_INVENTORY_FOCUS_H
#include <climits>
#include <3ds/types.h>

#include "ui_types.h"

enum { INVENTORY_CONTROL_GROUPS = 2u };
const UiSharedVector *inventory_focus_controls(void *screen, u32 group);
int inventory_focus_is_tab(void *screen, const UiButtonView *button);

UiButtonView *inventory_focus_find(void *screen, int id);
UiButtonView *inventory_focus_at(void *screen, float x, float y);
int inventory_focus_outside(void *screen, float x, float y);
bool inventory_focus_drop_gap(void *screen, float x, float y);
UiButtonView *inventory_focus_next(void *screen, const UiButtonView *current, float x, float y, int direction,
                                  int first_id = INT_MIN, int last_id = INT_MAX);

#endif
