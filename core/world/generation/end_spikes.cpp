#include "end_spikes.h"
#include "generation_random.h"
#include "generation_world.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include <algorithm>
#include <bit>
#include <cstddef>

namespace {
struct EndSpike {
    int x;
    int z;
    int radius;
    int height;
    bool guarded;
    u8 padding[3];
    float bounds[6];
    u32 bounds_state;
};
static_assert(sizeof(EndSpike) == 0x30);
static_assert(offsetof(EndSpike, height) == 0xC);
static_assert(offsetof(EndSpike, bounds) == 0x14);

struct SpikeVector {
    EndSpike *begin;
    EndSpike *end;
    EndSpike *capacity;
};
static_assert(sizeof(SpikeVector) == 12);

constinit NuMC3DS_Hook spikes_hook{};
constinit NuMC3DS_Hook spawn_height_hook{};

void get_spikes(SpikeVector *result, void *level) {
    if (!generation_world_is_infinite(level)) {
        reinterpret_cast<void (*)(SpikeVector *, void *)>(spikes_hook.trampoline)(result, level);
        // Limited worlds keep their chunk-contained spike placement with the taller End terrain
        for (auto *spike = result->begin; spike != result->end; spike++) {
            spike->height += 32;
        }
        return;
    }

    GenerationRandom random;
    generation_random_seed(&random, reinterpret_cast<u32 (*)(void *)>(SEAM_Level_getSeed)(level));
    int order[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (u32 i = 1; i < 10; i++) {
        u32 selected = reinterpret_cast<u32 (*)(void *)>(SEAM_Random_nextUInt)(&random) % (i + 1);
        std::swap(order[i], order[selected]);
    }

    *result = {};
    auto *memory = static_cast<EndSpike *>(reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(10 * sizeof(EndSpike)));
    if (!memory) {
        return;
    }
    result->begin = result->end = memory;
    result->capacity = memory + 10;
    const auto *sines = reinterpret_cast<const float *>(SEAM_Mth_sineTable);
    constexpr float pi = std::bit_cast<float>(0x40490FDBu);
    constexpr float sine_scale = std::bit_cast<float>(0x4622F983u);
    for (unsigned i = 0; i < 10; i++) {
        float angle = (sine_scale + sine_scale) * ((static_cast<float>(i) * 0.1f) * pi - pi);
        int x = static_cast<int>(sines[static_cast<unsigned>(static_cast<int>(angle + 16384.0f)) & 65535u] * 42.0f);
        int z = static_cast<int>(sines[static_cast<unsigned>(static_cast<int>(angle)) & 65535u] * 42.0f);
        int rank = order[i];
        reinterpret_cast<void *(*)(void *, int, int, int, int, bool)>(SEAM_EndSpike_ctor)(
            result->end, x, z, rank / 3 + 2, rank * 3 + 76, rank == 1 || rank == 2);
        result->end++;
    }
}

int spawn_height(void *) {
    return 50;
}
} // namespace

int end_spikes_install() {
    int result = hook_install_pair(&spikes_hook, SEAM_EndSpikes_getForLevel, get_spikes, 0xE92D4FF0u, 0xE24DDB02u);
    return result ? result : hook_install_pair(&spawn_height_hook, SEAM_TheEndDimension_spawnHeight, spawn_height,
                                              0xE3A00019u, 0xE12FFF1Eu);
}
