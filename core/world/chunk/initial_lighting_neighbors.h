#ifndef NUMC3DS_INITIAL_LIGHTING_NEIGHBORS_H
#define NUMC3DS_INITIAL_LIGHTING_NEIGHBORS_H

int initial_lighting_neighbors_install();

/* called when a dimension's RuntimeLightingManager is constructed */
void initial_lighting_neighbors_register(void *dimension);

#endif
