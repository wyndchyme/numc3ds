#include "spatial_nav.h"

void ui_spatial_init(UiSpatialGraph *graph, int wrap_enabled) {
    if (!graph) {
        return;
    }
    graph->count = 0;
    graph->current_index = -1;
    graph->wrap_enabled = wrap_enabled;
}

void ui_spatial_clear(UiSpatialGraph *graph) {
    if (!graph) {
        return;
    }
    graph->count = 0;
    graph->current_index = -1;
}

int ui_spatial_add(UiSpatialGraph *graph, int id, int x, int y, int width, int height, void *object) {
    if (!graph || graph->count >= UI_SPATIAL_MAX_NODES) {
        return -1;
    }
    UiSpatialNode *node = &graph->nodes[graph->count];
    node->id = id;
    node->x = x;
    node->y = y;
    node->width = width;
    node->height = height;
    node->active = 1;
    node->object = object;
    node->link_up = -1;
    node->link_down = -1;
    node->link_left = -1;
    node->link_right = -1;
    if (graph->current_index < 0) {
        graph->current_index = static_cast<int>(graph->count);
    }
    return static_cast<int>(graph->count++);
}

void ui_spatial_set_links(UiSpatialGraph *graph, int id, int up_id, int down_id, int left_id, int right_id) {
    UiSpatialNode *node = ui_spatial_find(graph, id);
    if (!node) {
        return;
    }
    node->link_up = up_id;
    node->link_down = down_id;
    node->link_left = left_id;
    node->link_right = right_id;
}

void ui_spatial_set_active(UiSpatialGraph *graph, int id, int active) {
    UiSpatialNode *node = ui_spatial_find(graph, id);
    if (node) {
        node->active = active;
    }
}

void ui_spatial_update_bounds(UiSpatialGraph *graph, int id, int x, int y, int width, int height) {
    UiSpatialNode *node = ui_spatial_find(graph, id);
    if (node) {
        node->x = x;
        node->y = y;
        node->width = width;
        node->height = height;
    }
}

UiSpatialNode *ui_spatial_find(UiSpatialGraph *graph, int id) {
    if (!graph) {
        return nullptr;
    }
    for (unsigned i = 0; i < graph->count; i++) {
        if (graph->nodes[i].id == id) {
            return &graph->nodes[i];
        }
    }
    return nullptr;
}

UiSpatialNode *ui_spatial_current(UiSpatialGraph *graph) {
    if (!graph || graph->current_index < 0 || static_cast<unsigned>(graph->current_index) >= graph->count) {
        return nullptr;
    }
    return &graph->nodes[graph->current_index];
}

int ui_spatial_select_id(UiSpatialGraph *graph, int id) {
    if (!graph) {
        return 0;
    }
    for (unsigned i = 0; i < graph->count; i++) {
        if (graph->nodes[i].id == id && graph->nodes[i].active) {
            graph->current_index = static_cast<int>(i);
            return 1;
        }
    }
    return 0;
}

int ui_spatial_select_index(UiSpatialGraph *graph, int index) {
    if (!graph || index < 0 || static_cast<unsigned>(index) >= graph->count) {
        return 0;
    }
    if (!graph->nodes[index].active) {
        return 0;
    }
    graph->current_index = index;
    return 1;
}

static int interval_gap(int a1, int a2, int b1, int b2) {
    if (a2 < b1) {
        return b1 - a2;
    }
    if (b2 < a1) {
        return a1 - b2;
    }
    return 0;
}

int ui_spatial_direction_score(UiRect current, UiRect candidate, int direction, int *score) {
    int current_right = current.x + current.width;
    int current_bottom = current.y + current.height;
    int candidate_right = candidate.x + candidate.width;
    int candidate_bottom = candidate.y + candidate.height;
    int major;
    int minor;

    switch (direction) {
        case UI_SPATIAL_NAV_UP:
            if (candidate_bottom > current.y + 2) {
                return 0;
            }
            major = current.y - candidate_bottom;
            minor = interval_gap(current.x, current_right, candidate.x, candidate_right);
            break;
        case UI_SPATIAL_NAV_DOWN:
            if (candidate.y < current_bottom - 2) {
                return 0;
            }
            major = candidate.y - current_bottom;
            minor = interval_gap(current.x, current_right, candidate.x, candidate_right);
            break;
        case UI_SPATIAL_NAV_LEFT:
            if (candidate_right > current.x + 2) {
                return 0;
            }
            major = current.x - candidate_right;
            minor = interval_gap(current.y, current_bottom, candidate.y, candidate_bottom);
            break;
        case UI_SPATIAL_NAV_RIGHT:
            if (candidate.x < current_right - 2) {
                return 0;
            }
            major = candidate.x - current_right;
            minor = interval_gap(current.y, current_bottom, candidate.y, candidate_bottom);
            break;
        default:
            return 0;
    }

    /* Overlapping spans have no cross-axis penalty, keeping unequal-sized
       controls in their row or column during directional navigation */
    *score = major * 2 + minor * 5;
    return 1;
}

int ui_spatial_navigate(UiSpatialGraph *graph, int direction) {
    int best_index = -1;
    int best_score = 0x7FFFFFFF;

    if (!graph || graph->count == 0) {
        return -1;
    }
    if (graph->current_index < 0 || static_cast<unsigned>(graph->current_index) >= graph->count) {
        for (unsigned i = 0; i < graph->count; i++) {
            if (graph->nodes[i].active) {
                graph->current_index = static_cast<int>(i);
                return graph->current_index;
            }
        }
        return -1;
    }

    UiSpatialNode *curr = &graph->nodes[graph->current_index];

    {
        int link = -1;
        if (direction == UI_SPATIAL_NAV_UP) {
            link = curr->link_up;
        } else if (direction == UI_SPATIAL_NAV_DOWN) {
            link = curr->link_down;
        } else if (direction == UI_SPATIAL_NAV_LEFT) {
            link = curr->link_left;
        } else if (direction == UI_SPATIAL_NAV_RIGHT) {
            link = curr->link_right;
        }

        if (link >= 0) {
            for (unsigned i = 0; i < graph->count; i++) {
                if (graph->nodes[i].id == link && graph->nodes[i].active) {
                    graph->current_index = static_cast<int>(i);
                    return static_cast<int>(i);
                }
            }
        }
    }

    for (unsigned i = 0; i < graph->count; i++) {
        if (static_cast<int>(i) == graph->current_index) {
            continue;
        }
        UiSpatialNode *cand = &graph->nodes[i];
        if (!cand->active) {
            continue;
        }

        UiRect current_bounds = {curr->x, curr->y, curr->width, curr->height};
        UiRect candidate_bounds = {cand->x, cand->y, cand->width, cand->height};
        int score;
        if (!ui_spatial_direction_score(current_bounds, candidate_bounds, direction, &score)) {
            continue;
        }
        if (score < best_score) {
            best_score = score;
            best_index = static_cast<int>(i);
        }
    }

    if (best_index < 0 && graph->wrap_enabled) {
        int wrap_best = -1;
        int wrap_ext = (direction == UI_SPATIAL_NAV_UP || direction == UI_SPATIAL_NAV_LEFT) ? -1 : 0x7FFFFFFF;

        for (unsigned i = 0; i < graph->count; i++) {
            UiSpatialNode *cand = &graph->nodes[i];
            if (!cand->active) {
                continue;
            }

            int cand_cx = cand->x + cand->width / 2;
            int cand_cy = cand->y + cand->height / 2;

            if (direction == UI_SPATIAL_NAV_UP) {
                if (cand_cy > wrap_ext) {
                    wrap_ext = cand_cy;
                    wrap_best = static_cast<int>(i);
                }
            } else if (direction == UI_SPATIAL_NAV_DOWN) {
                if (cand_cy < wrap_ext) {
                    wrap_ext = cand_cy;
                    wrap_best = static_cast<int>(i);
                }
            } else if (direction == UI_SPATIAL_NAV_LEFT) {
                if (cand_cx > wrap_ext) {
                    wrap_ext = cand_cx;
                    wrap_best = static_cast<int>(i);
                }
            } else if (direction == UI_SPATIAL_NAV_RIGHT) {
                if (cand_cx < wrap_ext) {
                    wrap_ext = cand_cx;
                    wrap_best = static_cast<int>(i);
                }
            }
        }
        best_index = wrap_best;
    }

    if (best_index >= 0) {
        graph->current_index = best_index;
    }
    return graph->current_index;
}
