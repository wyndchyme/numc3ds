#ifndef NUMC3DS_INVENTORY_INPUT_H
#define NUMC3DS_INVENTORY_INPUT_H

void inventory_input_axes(float *x, float *y);
void inventory_input_touch(void *screen, int raw_x, int raw_y, int *x, int *y);

#endif
