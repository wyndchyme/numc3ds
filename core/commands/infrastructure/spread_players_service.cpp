#include "../spread_players_service.h"
#include "../command_random.h"
#include "../entity_teleport.h"
#include "../block_mutation_service.h"
#include "../../internal.h"
#include "world/world_views.h"
#include <limits>
#include <memory>

struct SpreadPosition {
    float x, z;
};
using BlockSourceTopRainPosFn = void (*)(int *, void *, const int *);
using BlockSourceMaterialFn = void *(*)(void *, const int *);
enum { MATERIAL_LIQUID_FLAG = 8, FIRE_BLOCK_ID = 51 };

static float vector_length(float x, float z) {
    return fast_sqrt(x * x + z * z);
}

static void randomize_position(CommandRandom *random, SpreadPosition *position, float low_x, float low_z, float width) {
    constexpr double unit = 0x1p-32;
    const float z = static_cast<float>(static_cast<float>(command_random_local_next_u32(random)) * unit);
    const float x = static_cast<float>(static_cast<float>(command_random_local_next_u32(random)) * unit);
    position->x = x * width + low_x;
    position->z = z * width + low_z;
}

static int clamp_position(SpreadPosition *position, float low_x, float low_z, float high_x, float high_z) {
    int changed = 0;
    if (position->x < low_x) {
        position->x = low_x;
        changed = 1;
    } else if (position->x > high_x) {
        position->x = high_x;
        changed = 1;
    }
    if (position->z < low_z) {
        position->z = low_z;
        changed = 1;
    } else if (position->z > high_z) {
        position->z = high_z;
        changed = 1;
    }
    return changed;
}

static int position_is_safe(void *source, const SpreadPosition *position) {
    int block_position[3], rain_position[3], ground_position[3];
    block_position[0] = fast_floor(position->x);
    block_position[1] = 0;
    block_position[2] = fast_floor(position->z);
    reinterpret_cast<BlockSourceTopRainPosFn>(SEAM_BlockSource_getTopRainBlockPos)(rain_position, source,
                                                                                   block_position);
    ground_position[0] = rain_position[0];
    ground_position[1] = rain_position[1] - 1;
    ground_position[2] = rain_position[2];
    void *material = reinterpret_cast<BlockSourceMaterialFn>(SEAM_BlockSource_getMaterialXYZ)(source, ground_position);
    return material && !*(static_cast<const u8 *>(material) + MATERIAL_LIQUID_FLAG) &&
           command_block_read_id(source, rain_position) != FIRE_BLOCK_ID;
}

static int spread_positions(CommandRandom *random, void *source, SpreadPosition *positions, unsigned count,
                            float spread_distance, float low_x, float low_z, float high_x, float high_z, float width,
                            SpreadPlayersResult *result) {
    unsigned index;
    for (unsigned int iteration = 0; iteration < 10000; iteration++) {
        int changed = 0;
        result->minimum_distance = std::numeric_limits<float>::max();
        for (index = 0; index < count; index++) {
            float sum_x = 0.0f;
            float sum_z = 0.0f;
            unsigned nearby = 0;
            for (unsigned int other = 0; other < count; other++) {
                if (other != index) {
                    float dx = positions[other].x - positions[index].x, dz = positions[other].z - positions[index].z,
                          distance = vector_length(dx, dz);
                    if (distance < spread_distance) {
                        sum_x += dx;
                        sum_z += dz;
                        nearby++;
                    }
                    if (distance < result->minimum_distance) {
                        result->minimum_distance = distance;
                    }
                }
            }
            if (nearby) {
                sum_x /= static_cast<float>(nearby);
                sum_z /= static_cast<float>(nearby);
                float length = vector_length(sum_x, sum_z);
                if (length >= 0.0001f) {
                    positions[index].x -= sum_x / length;
                    positions[index].z -= sum_z / length;
                } else if (length <= 0.0f) {
                    randomize_position(random, &positions[index], low_x, low_z, width);
                }
                changed = 1;
            }
            if (clamp_position(&positions[index], low_x, low_z, high_x, high_z)) {
                changed = 1;
            }
        }
        if (!changed) {
            for (index = 0; index < count; index++) {
                if (!position_is_safe(source, &positions[index])) {
                    randomize_position(random, &positions[index], low_x, low_z, width);
                    changed = 1;
                }
            }
            if (!changed) {
                return iteration < 9999;
            }
        }
    }
    return 0;
}

int command_spread_players(void *source, std::span<void *const> targets, float center_x, float center_z,
                           float spread_distance, float max_range, SpreadPlayersResult *result) {
    CommandRandom random;
    float low_x = center_x - max_range, low_z = center_z - max_range, high_x = center_x + max_range,
          high_z = center_z + max_range;
    if (!source || targets.empty() || !command_random_construct(&random)) {
        return 0;
    }
    std::unique_ptr<SpreadPosition[], decltype(s->host.heap_free)> positions(
        static_cast<SpreadPosition *>(s->host.heap_alloc(targets.size() * sizeof(SpreadPosition))), s->host.heap_free);
    if (!positions) {
        return 0;
    }
    const unsigned target_count = targets.size();
    const float width = max_range + max_range;
    unsigned int index;
    for (index = 0; index < target_count; index++) {
        randomize_position(&random, &positions[index], low_x, low_z, width);
    }
    if (!spread_positions(&random, source, positions.get(), target_count, spread_distance, low_x, low_z, high_x, high_z,
                          width, result)) {
        return 0;
    }
    for (index = 0; index < target_count; index++) {
        int block_position[3] = {fast_floor(positions[index].x), static_cast<BlockSourceView *>(source)->height - 1,
                                 fast_floor(positions[index].z)};
        float position[3];
        position[0] = static_cast<float>(block_position[0]) + 0.5f;
        position[1] = static_cast<float>((reinterpret_cast<int (*)(void *, const int *, int, int)>(
                          SEAM_BlockSource_getAboveTopSolidBlock))(source, block_position, 0, 0)) +
                      1.0f;
        position[2] = static_cast<float>(block_position[2]) + 0.5f;
        if (!native_entity_teleport(targets[index], position)) {
            return 0;
        }
    }
    return 1;
}
