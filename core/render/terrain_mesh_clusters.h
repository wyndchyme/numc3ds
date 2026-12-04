#ifndef NUMC3DS_TERRAIN_MESH_CLUSTERS_H
#define NUMC3DS_TERRAIN_MESH_CLUSTERS_H

enum {
    TERRAIN_CLUSTER_SHIFT = 6,
    TERRAIN_FINE_SHIFT = 2,
    TERRAIN_CLUSTER_QUADS = 1u << TERRAIN_CLUSTER_SHIFT,
    TERRAIN_CLUSTER_INDICES = TERRAIN_CLUSTER_QUADS * 6,
    TERRAIN_FINE_QUADS = 1u << TERRAIN_FINE_SHIFT,
    TERRAIN_FINE_INDICES = TERRAIN_FINE_QUADS * 6,
    TERRAIN_FINE_PER_CLUSTER = TERRAIN_CLUSTER_QUADS / TERRAIN_FINE_QUADS,
    TERRAIN_FINE_SCALE = 16,
    /* facing values are axis * 2 + 1 for a positive outward normal */
    TERRAIN_FACING_MIXED = 0xFF,
};

struct TerrainMeshCluster {
    float low[3], high[3];
    /* Outward normal shared by every quad, from triangle winding, or TERRAIN_FACING_MIXED */
    unsigned char facing;
};

struct TerrainFineCluster {
    short low[3], high[3];
};

struct TerrainClusterVisibility {
    unsigned revision, era;
    unsigned short children[2];
    unsigned valid;
};

TerrainMeshCluster *terrain_mesh_clusters_measure(const void *tessellator, const void *vertices, unsigned vertex_count,
                                                  unsigned stride, unsigned *indices);
const TerrainFineCluster *terrain_mesh_clusters_fine(const TerrainMeshCluster *clusters);
TerrainClusterVisibility *terrain_mesh_clusters_visibility(const TerrainMeshCluster *clusters);
void terrain_mesh_clusters_release(TerrainMeshCluster **clusters);
void terrain_mesh_clusters_usage(unsigned *total, unsigned *fine);

#endif
