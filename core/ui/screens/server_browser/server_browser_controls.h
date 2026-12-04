#ifndef NUMC3DS_SERVER_BROWSER_CONTROLS_H
#define NUMC3DS_SERVER_BROWSER_CONTROLS_H

#include "ui_controls.h"

enum ServerBrowserControlId {
    SERVER_BROWSER_ADD = 0x760,
    SERVER_BROWSER_NEARBY,
    SERVER_BROWSER_SAVED,
    SERVER_BROWSER_FEATURED_HEADING,
    SERVER_BROWSER_SAVED_HEADING,
    SERVER_BROWSER_EDIT_BASE = 0x780
};

struct ServerBrowserControls {
    UiControlSet controls;
    int active_tab;
    u8 tab_latched[2];
};

int server_browser_controls_build(ServerBrowserControls *browser, void *screen);
void server_browser_controls_set_tab(ServerBrowserControls *browser, int tab);
void server_browser_controls_select_child(void *screen, unsigned child);
bool server_browser_controls_is_heading(void *object);
void server_browser_controls_destroy(ServerBrowserControls *browser);

#endif
