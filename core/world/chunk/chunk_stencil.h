#ifndef NUMC3DS_CHUNK_STENCIL_H
#define NUMC3DS_CHUNK_STENCIL_H

/* player::tickWorld's chunk stencil: (x, z) chunk offset pairs around the player */
const int *chunk_stencil_offsets();
unsigned chunk_stencil_entries();
unsigned chunk_stencil_loading_units();
int chunk_stencil_reach();

#endif
