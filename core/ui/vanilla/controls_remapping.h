#ifndef NUMC3DS_CONTROLS_REMAPPING_H
#define NUMC3DS_CONTROLS_REMAPPING_H
void controls_remapping_build(void *screen);
void controls_remapping_before_select(void *screen, int category);
void controls_remapping_select(void *screen, int category);
int controls_remapping_dispatch(void *screen, void *button);
void controls_remapping_destroy(void *screen);
#endif
