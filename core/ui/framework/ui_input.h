#ifndef NUMC3DS_UI_INPUT_H
#define NUMC3DS_UI_INPUT_H

struct UiMenuBindings {
    int up;
    int down;
    int left;
    int right;
    int ok;
    int cancel;
};

int ui_input_binding(void *screen, const char *name);
int ui_client_input_binding(void *client, const char *name);
UiMenuBindings ui_resolve_input_bindings(void *screen);
int ui_input_navigation_direction(const UiMenuBindings &bindings, int binding);

#endif
