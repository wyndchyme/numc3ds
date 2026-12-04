#ifndef NUMC3DS_INVENTORY_TABS_H
#define NUMC3DS_INVENTORY_TABS_H

int inventory_tab_at(void *screen, float x, float y);
int inventory_tab_nearest(void *screen, float x);
int inventory_tab_neighbor(void *screen, int index, int direction);
bool inventory_tab_center(void *screen, int index, float &x, float &y);
void inventory_tab_activate(void *screen, int index);

#endif
