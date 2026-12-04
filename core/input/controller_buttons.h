#ifndef NUMC3DS_CONTROLLER_BUTTONS_H
#define NUMC3DS_CONTROLLER_BUTTONS_H
struct ControllerButton {
    int key, glyph;
    const char *name_key, *name;
};
const ControllerButton *controller_button(int key);
#endif
