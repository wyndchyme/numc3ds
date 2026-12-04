#ifndef NUMC3DS_OVERWORLD_DENSITY_H
#define NUMC3DS_OVERWORLD_DENSITY_H

enum { OVERWORLD_DENSITY_SAMPLES = 5 * 17 * 5 };

void overworld_get_heights(void *source, float *output, void *const *biomes, int x, int y, int z);
int overworld_density_install_hooks();

#endif
