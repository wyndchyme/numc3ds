#ifndef NUMC3DS_UI_GRID_ROW_H
#define NUMC3DS_UI_GRID_ROW_H

#include "ui_runtime.h"

int ui_grid_resolve_control_column(void *container, const UiIntVector *rows, int row, int *column, int *child_index);

int ui_grid_append_row(void *screen, void *container, UiIntVector *rows, UiShared *left, UiShared *right,
                       void *target_before);
int ui_grid_append_action(void *screen, void *container, UiIntVector *rows, const UiShared *button);
int ui_grid_insert_row_before(void *screen, void *container, UiIntVector *rows, UiShared *left, UiShared *right,
                              void *anchor_elem, int row_height);
int ui_grid_insert_top(void *screen, void *container, UiIntVector *rows, UiShared *item, int width, int height,
                       int shift_y);
void ui_grid_sync_label_access(void *container, const UiIntVector *rows);
int ui_grid_remove_row_containing(void *container, UiIntVector *rows, void *object);

#endif
