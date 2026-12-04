#include "structure_placement.h"
#include "generation_random.h"
#include "end_structure_placement.h"
#include "nether_structure_placement.h"
#include "stronghold_placement.h"
#include "stronghold_region.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../util/math_util.h"

enum {
    CONTEXT_SEED = 0x30,
    STRONGHOLD_READY = 0x30,
    STRONGHOLD_POSITIONS = 0x34,
    STRONGHOLD_VILLAGE = 0x4C,
    MANSION_SPACING = 0x30,
    MANSION_SEPARATION = 0x34,
    MANSION_BIOMES = 0x38,
    FEATURE_TEST_SLOT = 0x18 / sizeof(void *),
    BIOME_AREA_SLOT = 0x1C / sizeof(void *),
    QUARTER_TURN = 16384,
    ANGLE_MASK = 65535,
};

constinit static NuMC3DS_Hook stronghold_hook{}, mansion_hook{}, stronghold_candidate_hook{};
static const float pi = 0x1.921fb6p+1f;
static const float radians_to_index = 0x1.45f306p+13f;

static u32 next(void *random) {
    return (reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt))(random);
}

/* MCPE 1.1.5 StrongholdFeature::generatePositions, with the 3DS feature layout */
static void generate_positions(void *feature, void *random, void *biomes) {
    if (!stronghold_placement_is_infinite(feature)) {
        reinterpret_cast<void (*)(void *, void *, void *)>(stronghold_hook.trampoline)(feature, random, biomes);
        return;
    }
    generation_random_seed(random, *reinterpret_cast<const u32 *>(static_cast<const u8 *>(biomes) + CONTEXT_SEED));
    float fraction = static_cast<float>(static_cast<double>(next(random)) * 0x1p-32);
    float angle = pi * (fraction + fraction);
    int radius = static_cast<int>(next(random) & 15u) + 40;
    int found = 0;
    const float *sines = reinterpret_cast<const float *>(SEAM_Mth_sineTable);
    void *village = *reinterpret_cast<void **>(static_cast<u8 *>(feature) + STRONGHOLD_VILLAGE);
    using TestFn = int (*)(void *, void *, void *, const int *);
    TestFn test = reinterpret_cast<TestFn>((*static_cast<void ***>(village))[FEATURE_TEST_SLOT]);
    while (found < 3) {
        float index = angle * radians_to_index;
        int z =
            fast_floor(sines[static_cast<unsigned>(static_cast<int>(index)) & ANGLE_MASK] * static_cast<float>(radius));
        int x = fast_floor(
            sines[static_cast<unsigned>(static_cast<int>(index + static_cast<float>(QUARTER_TURN))) & ANGLE_MASK] *
            static_cast<float>(radius));
        int passed = 0;
        for (int cx = x - 8; cx <= x + 7 && !passed; cx++) {
            for (int cz = z - 8; cz <= z + 7; cz++) {
                int candidate[2] = {cx, cz};
                if (test(village, biomes, random, candidate) == 1) {
                    int *position =
                        reinterpret_cast<int *>(static_cast<u8 *>(feature) + STRONGHOLD_POSITIONS) + found * 2;
                    position[0] = cx;
                    position[1] = cz;
                    found++;
                    passed = 1;
                    break;
                }
            }
        }
        radius += passed ? 8 : 4;
        angle += (passed ? 0.6f : 0.25f) * pi;
    }
    *(static_cast<u8 *>(feature) + STRONGHOLD_READY) = 1;
}

static int draw(void *random, int bound) {
    return bound ? static_cast<int>(next(random) % static_cast<unsigned>(bound)) : 0;
}

/* MCPE 1.1.5 WoodlandMansionFeature::isFeatureChunk */
static int mansion_candidate(void *feature, void *biomes, void *random, const int chunk[2]) {
    const auto *source = *reinterpret_cast<const u8 *const *>(static_cast<const u8 *>(feature) + 0x44);
    if (!generation_world_is_infinite(*reinterpret_cast<void *const *>(source + 8))) {
        return reinterpret_cast<int (*)(void *, void *, void *, const int *)>(mansion_hook.trampoline)(
            feature, biomes, random, chunk);
    }
    int spacing = *reinterpret_cast<const int *>(static_cast<const u8 *>(feature) + MANSION_SPACING);
    int bound = spacing - *reinterpret_cast<const int *>(static_cast<const u8 *>(feature) + MANSION_SEPARATION);
    int x = chunk[0] < 0 ? chunk[0] + 1 - spacing : chunk[0];
    int z = chunk[1] < 0 ? chunk[1] + 1 - spacing : chunk[1];
    x /= spacing;
    z /= spacing;
    reinterpret_cast<void (*)(void *, int, int, int, void *)>(SEAM_StructureRandom_seedFromRegion)(random, x, z,
                                                                                                   10387319, biomes);
    int x0 = draw(random, bound), x1 = draw(random, bound);
    int z0 = draw(random, bound), z1 = draw(random, bound);
    x = x * spacing + (x0 + x1) / 2;
    z = z * spacing + (z0 + z1) / 2;
    if (chunk[0] != x || chunk[1] != z) {
        return 0;
    }
    using AreaFn = int (*)(void *, int, int, int, const void *);
    return (reinterpret_cast<AreaFn>((*static_cast<void ***>(biomes))[BIOME_AREA_SLOT]))(
               biomes, x * 16 + 8, z * 16 + 8, 32, static_cast<u8 *>(feature) + MANSION_BIOMES) != 0;
}

static int stronghold_candidate(void *feature, void *biomes, void *random, const int chunk[2]) {
    if (!stronghold_placement_is_infinite(feature)) {
        return reinterpret_cast<int (*)(void *, void *, void *, const int *)>(stronghold_candidate_hook.trampoline)(
            feature, biomes, random, chunk);
    }
    auto *bytes = static_cast<u8 *>(feature);
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(bytes + 0x50);
    if (!bytes[STRONGHOLD_READY]) {
        generate_positions(feature, random, biomes);
    }
    const auto *positions = reinterpret_cast<const int *>(bytes + STRONGHOLD_POSITIONS);
    bool fixed = false;
    for (int i = 0; i < 3; i++) {
        fixed |= positions[i * 2] == chunk[0] && positions[i * 2 + 1] == chunk[1];
    }
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(bytes + 0x50);
    if (fixed) {
        return 1;
    }
    u32 radius = *reinterpret_cast<const u32 *>(bytes + 0x68);
    u32 x = static_cast<u32>(chunk[0]), z = static_cast<u32>(chunk[1]);
    if (x * x + z * z < radius * radius) {
        return 0;
    }
    int spacing = *reinterpret_cast<const int *>(bytes + 0x60);
    int center[2] = {
        fast_floor(static_cast<float>(chunk[0]) / static_cast<float>(spacing)) * spacing + spacing / 2,
        fast_floor(static_cast<float>(chunk[1]) / static_cast<float>(spacing)) * spacing + spacing / 2};
    u32 candidate[3];
    reinterpret_cast<void (*)(u32 *, void *, void *, const int *)>(SEAM_StrongholdFeature_rollRegion)(
        candidate, feature, biomes, center);
    return static_cast<u8>(candidate[0]) && static_cast<s32>(candidate[1]) == chunk[0] &&
           static_cast<s32>(candidate[2]) == chunk[1];
}

int structure_placement_install() {
    int result = hook_install_pair(&stronghold_hook, SEAM_StrongholdFeature_generatePositions, generate_positions,
                                   0xE92D4FF7u, 0xE1A07000u);
    if (!result) {
        result = hook_install_pair(&mansion_hook, SEAM_WoodlandMansionFeature_isFeatureChunk, mansion_candidate,
                                   0xE92D4FFFu, 0xE24DD01Cu);
    }
    if (!result) {
        result = hook_install_pair(&stronghold_candidate_hook, SEAM_StrongholdFeature_isFeatureChunk,
                                   stronghold_candidate, 0xE92D40F8u, 0xE1A04000u);
    }
    if (!result) {
        result = stronghold_region_install();
    }
    if (!result) {
        result = end_structure_placement_install();
    }
    return result ? result : nether_structure_placement_install();
}
