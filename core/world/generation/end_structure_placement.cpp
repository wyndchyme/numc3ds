#include "end_structure_placement.h"
#include "end_terrain.h"
#include "end_terrain_buffer.h"
#include "generation_random.h"
#include "generation_world.h"
#include "../chunk/level_chunk_blocks.h"
#include "../world_views.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook candidate_hook{}, ground_hook{};

static int ground_height(const int chunk[2], void *dimension, void *source) {
    EndTerrainBuffer terrain = end_terrain_buffer_allocate();
    if (!terrain) {
        return 0;
    }
    alignas(8) u8 temporary_chunk[0xBE8];
    reinterpret_cast<void *(*)(void *, void *, const int *, int)>(SEAM_LevelChunk_constructor)(
        temporary_chunk, dimension, chunk, 0);
    EndTerrainVolume volume{terrain.get(), terrain.get() + 32768, nullptr, 0, 16, 128, 16};
    auto prepare = reinterpret_cast<void (*)(void *, void *, int, int)>((*static_cast<void ***>(source))[0x58 / 4]);
    prepare(source, &volume, chunk[0], chunk[1]);
    reinterpret_cast<void (*)(void *, const u8 *, const u8 *, int)>(SEAM_LevelChunk_setAllBlockIDs)(
        temporary_chunk, terrain.get(), terrain.get() + 32768, static_cast<s16>(volume.height));
    GenerationRandom random;
    generation_random_seed(&random, static_cast<u32>(chunk[1]) * 10387313u + static_cast<u32>(chunk[0]));
    u32 rotation = reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt)(&random) & 3u;
    u8 other_x = rotation == 1 || rotation == 2 ? 2 : 12;
    u8 other_z = rotation == 2 || rotation == 3 ? 2 : 12;
    const ChunkBlockPos columns[] = {
        {7, 7, 0}, {7, other_z, 0}, {other_x, 7, 0}, {other_x, other_z, 0}};
    int minimum = 256;
    for (auto position : columns) {
        position.y = static_cast<s16>(static_cast<const DimensionView *>(dimension)->height - 1);
        int dimension_id = reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(dimension))[0xB8 / 4])(dimension);
        int height = reinterpret_cast<int (*)(void *, const ChunkBlockPos *, int, int, int)>(
            SEAM_LevelChunk_getAboveTopSolidBlock)(temporary_chunk, &position, dimension_id, 0, 0);
        if (height < minimum) {
            minimum = height;
        }
    }
    reinterpret_cast<void (*)(void *)>(SEAM_LevelChunk_destructor)(temporary_chunk);
    return minimum;
}

static int city_candidate(const void *feature, void *biomes, void *random, const int chunk[2]) {
    auto *source = *reinterpret_cast<void *const *>(static_cast<const u8 *>(feature) + 0x30);
    const void *level = *reinterpret_cast<void *const *>(static_cast<const u8 *>(source) + 8);
    if (!generation_world_is_infinite(level)) {
        return reinterpret_cast<int (*)(const void *, void *, void *, const int *)>(candidate_hook.trampoline)(
            feature, biomes, random, chunk);
    }
    int region_x = (chunk[0] < 0 ? chunk[0] - 19 : chunk[0]) / 20;
    int region_z = (chunk[1] < 0 ? chunk[1] - 19 : chunk[1]) / 20;
    reinterpret_cast<void (*)(void *, int, int, int, void *)>(SEAM_StructureRandom_seedFromRegion)(
        random, region_x, region_z, 10387313, biomes);
    auto next = reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt);
    u32 x0 = next(random) % 9, x1 = next(random) % 9;
    u32 z0 = next(random) % 9, z1 = next(random) % 9;
    if (chunk[0] != region_x * 20 + static_cast<int>((x0 + x1) / 2) ||
        chunk[1] != region_z * 20 + static_cast<int>((z0 + z1) / 2)) {
        return 0;
    }
    s64 x = chunk[0], z = chunk[1];
    if (static_cast<u64>(x * x) + static_cast<u64>(z * z) <= 4096 ||
        !(end_island_height(source, chunk[0], chunk[1], 1, 1) >= 0.0f)) {
        return 0;
    }
    void *dimension = *reinterpret_cast<void **>(static_cast<u8 *>(source) + 0xC);
    return ground_height(chunk, dimension, source) >= 60;
}

int end_structure_placement_install() {
    int result = hook_install_pair(&candidate_hook, SEAM_EndCityFeature_isFeatureChunk, city_candidate,
                                   0xE92D41F0u, 0xE1A06003u);
    return result ? result : hook_install_pair(&ground_hook, SEAM_EndCityStart_groundHeight, ground_height,
                                              0xE92D5FF0u, 0xE24DDC56u);
}
