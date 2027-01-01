#include "opt.h"

#include "math/aabb_fast.h"
#include "math/math_fast.h"
#include "memory/heap_search_fast.h"
#include "memory/small_block_cache.h"
#include "memory/heap_first_fit.h"
#include "numc3ds_perf_diagnostics.h"
/* BlockPos fast paths are installed in-place by Build-Loose-Patch.ps1 */

#include "render/matrix_stack_fast.h"
/* BlockSource::occludes is installed in-place by Build-Loose-Patch.ps1 */
#include "render/uv_fast.h"
#include "render/ao_blend_fast.h"
#include "render/ao_face_fast.h"
#include "render/hidden_block_fast.h"
#include "render/liquid_fast.h"
#include "render/leaf_occlusion.h"
#include "render/face_mask_fast.h"
#include "render/region_cache_fast.h"
#include "render/flat_lighting_fast.h"
#include "render/tessellator_fast.h"
#include "render/frustum_cull_fast.h"
#include "render/leaf_cull_fast.h"

#include "lighting/lighting_queue.h"
#include "lighting/light_read_fast.h"
#include "lighting/light_propagate_fast.h"
#include "lighting/particle_light_fast.h"
#include "particle/particle_fast.h"
#include "particle/pickup_tick_fast.h"

#include "levelgen/noise_fast.h"
#include "levelgen/layer_random_fast.h"
#include "levelgen/random_bound_fast.h"
#include "levelgen/tree_corner_parity.h"
#include "levelgen/ore_angle_parity.h"
#include "levelgen/worldgen_context_fast.h"
#include "levelgen/structure_test_fast.h"
#include "levelgen/climate_edge_fast.h"
#include "levelgen/vines_fast.h"
#include "levelgen/cave_neighbors_fast.h"
#include "levelgen/raw_biome_cache.h"
#include "world/structure_search_fast.h"
#include "world/chunk_inflate_fast.h"
#include "world/block_read_fast.h"
#include "world/feature_write_fast.h"
#include "world/biome_read_fast.h"
#include "world/chunk_deserialize_fast.h"
#include "world/chunk_tick_fast.h"
#include "world/block_arrival_fast.h"
#include "world/block_entity_tick_scratch.h"
#include "world/leave_writes_fast.h"
#include "world/chunk_storage_fast.h"
#include "world/leave_reload_fast.h"
#include "network/player_entity_scan_fast.h"
#include "entity/inventory_sync_fast.h"
#include "world/map_save_fast.h"
#include "world/value_read_fast.h"
#include "fs/directory_size_fast.h"
#include "fs/romfs_table_cache.h"
#include "world/loot_table_fast.h"
#include "world/tick_lookups_fast.h"

#include "entity/entity_fast.h"
#include "entity/entity_loading_preloads.h"
#include "entity/entity_definition_merge.h"
#include "entity/mob_ai_fast.h"

#include "ui/font_fast.h"

int opt_install_hooks() {
    int r = pickup_tick_fast_install_hooks();
    if (r) {
        return r;
    }

    if ((r = heap_search_fast_install_hooks())) {
        return r;
    }
#if NUMC3DS_PERF_DIAGNOSTICS
    if ((r = heap_first_fit_install())) {
        return r;
    }
#endif
#ifndef NUMC3DS_SMALL_BLOCK_CACHE
#define NUMC3DS_SMALL_BLOCK_CACHE 1
#endif
#if NUMC3DS_SMALL_BLOCK_CACHE
    if ((r = small_block_cache_install())) {
        return r;
    }
#endif
    if ((r = layer_random_fast_install_hooks())) {
        return r;
    }
    if ((r = random_bound_fast_install_hooks())) {
        return r;
    }
    if ((r = tree_corner_parity_install_hooks())) {
        return r;
    }
    if ((r = ore_angle_parity_install_hooks())) {
        return r;
    }
    if ((r = worldgen_context_fast_install())) {
        return r;
    }
    if ((r = structure_test_fast_install())) {
        return r;
    }
    if ((r = structure_search_fast_install())) {
        return r;
    }
    if ((r = climate_edge_fast_install_hooks())) {
        return r;
    }
    if ((r = chunk_inflate_fast_install_hooks())) {
        return r;
    }

    if ((r = aabb_fast_install_hooks())) {
        return r;
    }
    if ((r = math_fast_install_hooks())) {
        return r;
    }

    if ((r = matrix_stack_fast_install_hooks())) {
        return r;
    }
    if ((r = uv_fast_install_hooks())) {
        return r;
    }
    if ((r = ao_blend_fast_install_hook())) {
        return r;
    }
    if ((r = ao_face_fast_install_hook())) {
        return r;
    }
    if ((r = hidden_block_fast_install_hooks())) {
        return r;
    }
    if ((r = liquid_fast_install_hook())) {
        return r;
    }
    if ((r = leaf_occlusion_install_hook())) {
        return r;
    }
    if ((r = face_mask_fast_install_hook())) {
        return r;
    }
    if ((r = region_cache_fast_install_hooks())) {
        return r;
    }
    if ((r = flat_lighting_fast_install_calls())) {
        return r;
    }
    if ((r = tessellator_fast_install_hooks())) {
        return r;
    }
    if ((r = frustum_cull_fast_install_hook())) {
        return r;
    }
    if ((r = leaf_cull_fast_install_hook())) {
        return r;
    }

    if ((r = lighting_queue_install_hooks())) {
        return r;
    }
    if ((r = light_read_fast_install_hooks())) {
        return r;
    }
    if ((r = light_propagate_fast_install_hooks())) {
        return r;
    }
    if ((r = particle_light_fast_install_hooks())) {
        return r;
    }
    if ((r = particle_fast_install_hooks())) {
        return r;
    }

    if ((r = noise_fast_install_hooks())) {
        return r;
    }
    if ((r = block_read_fast_install_hooks())) {
        return r;
    }
    if ((r = feature_write_fast_install_hooks())) {
        return r;
    }
    if ((r = vines_fast_install())) {
        return r;
    }
    if ((r = cave_neighbors_fast_install())) {
        return r;
    }
    if ((r = raw_biome_cache_install())) {
        return r;
    }
    if ((r = block_arrival_fast_install_hook())) {
        return r;
    }
    if ((r = biome_read_fast_install_hooks())) {
        return r;
    }
    if ((r = leave_reload_fast_install())) {
        return r;
    }
    if ((r = chunk_deserialize_fast_install_hooks())) {
        return r;
    }
    if ((r = leave_writes_fast_install())) {
        return r;
    }
    if ((r = block_entity_tick_scratch_install())) {
        return r;
    }
    if ((r = chunk_tick_fast_install_hooks())) {
        return r;
    }
    if ((r = player_entity_scan_fast_install())) {
        return r;
    }
    if ((r = chunk_storage_fast_install_hooks())) {
        return r;
    }
    if ((r = map_save_fast_install())) {
        return r;
    }
    if ((r = value_read_fast_install())) {
        return r;
    }
    if ((r = directory_size_fast_install_calls())) {
        return r;
    }
    if ((r = romfs_table_cache_install())) {
        return r;
    }
    if ((r = loot_table_fast_install())) {
        return r;
    }

    if ((r = entity_loading_preloads_install())) {
        return r;
    }
    if ((r = entity_definition_merge_install())) {
        return r;
    }
    if ((r = tick_lookups_fast_install())) {
        return r;
    }
    if ((r = entity_fast_install_hooks())) {
        return r;
    }
    if ((r = mob_ai_fast_install_hooks())) {
        return r;
    }
    if ((r = inventory_sync_fast_install_hooks())) {
        return r;
    }
    if ((r = font_fast_install_hooks())) {
        return r;
    }

    return 0;
}
