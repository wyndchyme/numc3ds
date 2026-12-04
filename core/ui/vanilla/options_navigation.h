#ifndef NUMC3DS_OPTIONS_NAVIGATION_H
#define NUMC3DS_OPTIONS_NAVIGATION_H

void options_navigation_reset(void *screen);
int options_navigation_before_select(void *screen, int category);
void options_navigation_after_select(void *screen, int category, int exited_category);
void options_navigation_refresh(void *screen, void (*rebuild)(void *));

#endif
