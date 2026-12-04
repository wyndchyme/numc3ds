#ifndef NUMC3DS_SERVER_BROWSER_SHORTCUTS_H
#define NUMC3DS_SERVER_BROWSER_SHORTCUTS_H

void server_browser_shortcuts_attach(void *screen, const int *active_tab, void (*dispatch)(void *, int));
void server_browser_shortcuts_detach(void *screen);

#endif
