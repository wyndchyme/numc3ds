#ifndef NUMC3DS_MESH_COST_TIMING_H
#define NUMC3DS_MESH_COST_TIMING_H

/* Splits section tessellation time into per-block work, lighting paths and
   block ids, reports one "NuMC3DS mesh-cost" line per second while SD logging
   is enabled */
int mesh_cost_timing_install();

enum MeshCostPart {
    MESH_COST_HIDDEN_TEST,   /* hidden_block_fast's enclosed-cube test, per block (sampled) */
    MESH_COST_LAYER_RESET,   /* region cache reset and prefill, per render layer */
    MESH_COST_AO_FACE,       /* ao_face_fast's port, per unverified face (sampled) */
    MESH_COST_CULL_BOUNDS,   /* complete section bounds after native tessellation */
    MESH_COST_SPATIAL_ORDER, /* spatial grouping of combined alpha-tested layers */
    MESH_COST_PARTS
};

/* timing hooks for work outside the timed native calls, both return 0 unless SD logging is on
   `mesh_cost_add` ignores a 0 start. `mesh_cost_start` times every call, `mesh_cost_sample` times 1 in 32 (for per
   block work), reported scaled to all calls */
unsigned mesh_cost_start();
unsigned mesh_cost_sample();
void mesh_cost_add(MeshCostPart part, unsigned started);
enum MeshCount {
    MESH_COUNT_ENCLOSED,        /* standard cubes the enclosed-cube test skipped */
    MESH_COUNT_NOT_ENCLOSED,    /* standard cubes left to the native face mask */
    MESH_COUNT_LIQUID_HIDDEN,   /* liquid blocks liquid_fast skipped */
    MESH_COUNT_AO_POWER,        /* shadePower calls ao_face_fast could not reuse */
    MESH_COUNT_MASK_CHECKED,    /* face masks face_mask_fast also built natively */
    MESH_COUNT_MASK_MISMATCHED, /* of those, masks whose bits differed */
    MESH_COUNTS
};

void mesh_cost_count(MeshCount count);

#endif
