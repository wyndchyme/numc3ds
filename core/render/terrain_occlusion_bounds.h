#ifndef NUMC3DS_TERRAIN_OCCLUSION_BOUNDS_H
#define NUMC3DS_TERRAIN_OCCLUSION_BOUNDS_H

#include "terrain_mesh_clusters.h"

int terrain_occlusion_bounds_install();
int terrain_occlusion_bounds_get(const void *chunk, float *low, float *high);
const TerrainMeshCluster *terrain_occlusion_bounds_clusters(const void *chunk, unsigned *indices);
void terrain_occlusion_bounds_invalidate();

#endif
