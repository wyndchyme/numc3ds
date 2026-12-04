#include "end_gateway_generation.h"
#include "end_terrain.h"
#include "end_terrain_buffer.h"
#include "generation_world.h"
#include "../storage/storage_views.h"
#include "../world_views.h"
#include "../../hook_manager.h"
#include "../../util/math_util.h"

constinit static NuMC3DS_Hook gateway_generation_hook{};

static void *find_end_generator(void *source) {
    for (auto *chunks = static_cast<ChunkSourceView *>(source); chunks;
         chunks = static_cast<ChunkSourceView *>(chunks->parent)) {
        if (chunks->vtable == SEAM_EndGenerator_vtable) {
            return chunks;
        }
    }
    return nullptr;
}

static int highest_section(void *generator, EndTerrainVolume *volume, int x, int z) {
    end_prepare_heights(generator, volume, x, z);
    u8 air = *reinterpret_cast<const u8 *>(SEAM_BlockID_air);
    for (int y = static_cast<int>(volume->height) - 1; y >= 0; y--) {
        for (u32 column = 0; column < 256; column++) {
            if (volume->begin[column * volume->height + static_cast<u32>(y)] != air) {
                return y;
            }
        }
    }
    return 0;
}

static void generate_gateway_exit(void *gateway, void *source) {
    const auto *region = static_cast<const BlockSourceView *>(source);
    if (!generation_world_is_infinite(region->level)) {
        reinterpret_cast<void (*)(void *, void *)>(gateway_generation_hook.trampoline)(gateway, source);
        return;
    }
    void *generator = find_end_generator(region->chunk_source);
    if (!generator) {
        const auto *dimension = static_cast<const DimensionView *>(region->dimension);
        generator = find_end_generator(dimension->player_chunk_source);
    }
    if (!generator) {
        reinterpret_cast<void (*)(void *, void *)>(gateway_generation_hook.trampoline)(gateway, source);
        return;
    }
    EndTerrainBuffer terrain = end_terrain_buffer_allocate();
    if (!terrain) {
        reinterpret_cast<void (*)()>(SEAM_Runtime_breakHandlerThunk)();
        return;
    }
    EndTerrainVolume volume{terrain.get(), terrain.get() + 32768, nullptr, 0, 16, 128, 16};
    const int *origin = static_cast<const BlockEntityView *>(gateway)->position;
    float dx = static_cast<float>(origin[0]);
    float dz = static_cast<float>(origin[2]);
    float length = fast_sqrt(dz * dz + dx * dx);
    if (length >= 0.0001f) {
        dx /= length;
        dz /= length;
    } else {
        dx = 0.0f;
        dz = 0.0f;
    }
    float x = dx * 1024.0f;
    float z = dz * 1024.0f;
    auto height = [&]() {
        return highest_section(generator, &volume, fast_floor(x), fast_floor(z));
    };
    if (height() > 0) {
        for (int step = 0; step < 16; step++) {
            x -= dx * 16.0f;
            z -= dz * 16.0f;
            if (height() <= 0) {
                break;
            }
        }
    }
    if (height() == 0) {
        for (int step = 0; step < 16; step++) {
            x += dx * 16.0f;
            z += dz * 16.0f;
            if (height() != 0) {
                break;
            }
        }
    }
    int destination[3] = {fast_floor(x), 0, fast_floor(z)};
    auto add = reinterpret_cast<void (*)(void *, const int *, const int *)>(SEAM_TheEndDimension_addGatewayChunkSource);
    add(region->dimension, origin, destination);
    add(region->dimension, destination, origin);
}

int end_gateway_generation_install() {
    return hook_install_pair(&gateway_generation_hook, SEAM_EndGateway_findExitPortal, generate_gateway_exit,
                             0xE92D4070u, 0xE1A04001u);
}
