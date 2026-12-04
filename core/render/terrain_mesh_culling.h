#ifndef NUMC3DS_TERRAIN_MESH_CULLING_H
#define NUMC3DS_TERRAIN_MESH_CULLING_H

#include "terrain_mesh_clusters.h"

enum { TERRAIN_CULL_OUTSIDE, TERRAIN_CULL_INTERSECT, TERRAIN_CULL_INSIDE, TERRAIN_CULL_VIEW_OUTSIDE = 1u << 5 };

struct TerrainMeshCull {
    const TerrainMeshCluster *clusters;
    const TerrainFineCluster *fine;
    TerrainClusterVisibility *visibility;
    unsigned revision, era, margin_index;
    unsigned indices, fine_count, frustums;
    float position[3];
    bool planes_ready;
    float planes[2][5][4];
    float fine_offsets[2][5];
    float margin;
    float local_eye[3];
    int back_faces;
};

void terrain_mesh_culling_prepare(const void *camera);
int terrain_mesh_culling_begin(const void *chunk, unsigned layer, const void *material, TerrainMeshCull *out);
unsigned terrain_mesh_culling_front_faces(const TerrainMeshCull *cull, unsigned parent, unsigned children);
unsigned terrain_mesh_culling_children(TerrainMeshCull *cull, unsigned parent);

#endif
