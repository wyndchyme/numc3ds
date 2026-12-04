#ifndef NUMC3DS_SPATIAL_NAV_H
#define NUMC3DS_SPATIAL_NAV_H

#include <3ds/types.h>
#include "ui_layout_math.h"

enum {
    UI_SPATIAL_NAV_UP = 1,
    UI_SPATIAL_NAV_DOWN = 2,
    UI_SPATIAL_NAV_LEFT = 3,
    UI_SPATIAL_NAV_RIGHT = 4,
    UI_SPATIAL_MAX_NODES = 208
};

struct UiSpatialNode {
    int id;
    int x, y, width, height;
    int active;
    void *object;
    int link_up;
    int link_down;
    int link_left;
    int link_right;
};

struct UiSpatialGraph {
    UiSpatialNode nodes[UI_SPATIAL_MAX_NODES];
    unsigned count;
    int current_index;
    int wrap_enabled;
};

void ui_spatial_init(UiSpatialGraph *graph, int wrap_enabled);
void ui_spatial_clear(UiSpatialGraph *graph);
int ui_spatial_add(UiSpatialGraph *graph, int id, int x, int y, int width, int height, void *object);
void ui_spatial_set_links(UiSpatialGraph *graph, int id, int up_id, int down_id, int left_id, int right_id);
void ui_spatial_set_active(UiSpatialGraph *graph, int id, int active);
void ui_spatial_update_bounds(UiSpatialGraph *graph, int id, int x, int y, int width, int height);

int ui_spatial_direction_score(UiRect current, UiRect candidate, int direction, int *score);
int ui_spatial_navigate(UiSpatialGraph *graph, int direction);
int ui_spatial_select_id(UiSpatialGraph *graph, int id);
int ui_spatial_select_index(UiSpatialGraph *graph, int index);
UiSpatialNode *ui_spatial_current(UiSpatialGraph *graph);
UiSpatialNode *ui_spatial_find(UiSpatialGraph *graph, int id);

#endif
