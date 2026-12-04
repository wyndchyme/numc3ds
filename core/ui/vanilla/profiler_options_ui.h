#ifndef NUMC3DS_PROFILER_OPTIONS_UI_H
#define NUMC3DS_PROFILER_OPTIONS_UI_H

#include "ui_types.h"

int profiler_options_ui_append_rows(void *screen, UiSharedVector *rows);
void profiler_options_ui_destroy();
int profiler_options_ui_frame_graph_enabled();
void profiler_options_ui_set_frame_graph(int enabled);

#endif
