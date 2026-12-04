#include <atomic>
#include "initial_lighting_neighbors.h"
#include "level_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* native initial lighting (0x0015A960) writes into the 3x3 without telling neighbor meshes, and the decoration
   reset (0x001597E4) also wipes light from neighbors
   after the worker's done, queue changed neighbor sections for main thread fireBrightnessChanged and recheck border
   cells via queueBlockForRelighting (0x004523E4) */

enum {
    CHUNK_DIMENSION = 0x04,
    CHUNK_X = 0x20,
    CHUNK_Z = 0x24,
    CHUNK_STATE = 0x38,
    CHUNK_HEIGHTMAP = 0x580, /* short per column, index x + z * 16 */
    CHUNK_DEFAULT_SKY = 0xB44,
    CHUNK_DEFAULT_BLOCK = 0xB45,
    CHUNK_FINISHED = 6,
    SECTION_LIGHT = 0x1800,
    SECTION_CELLS = 0x1000,
    SOURCE_GET_EXISTING_CHUNK = 2,
    DIMENSION_BLOCK_SOURCE = 0x50,
    DIMENSION_RELIGHTING = 0x13C,
    MANAGER_DIMENSION = 0x40,
    MAX_SECTIONS = 16,
    MAX_DIMENSIONS = 4,
    QUEUE_CAPACITY = 512,
    DRAIN_PER_FRAME = 24,
    CHECK_WAIT_FRAMES = 600,
    SEEDS_PER_SIDE = 16,
    MAX_LIGHT = 15
};

enum EntryKind { ENTRY_NOTIFY, ENTRY_CHECK };

struct InitialLightingEntry {
    void *dimension;
    EntryKind kind;
    int x, y, z;
    u32 waited;
};

constinit static NuMC3DS_Hook lighting_hook{}, frame_hook{}, destruct_hook{};
constinit static InitialLightingEntry queue[QUEUE_CAPACITY]{};
constinit static u32 head{}, tail{};
constinit static std::atomic_flag queue_lock{};
constinit static void *dimensions[MAX_DIMENSIONS]{};

static void lock() {
    while (std::atomic_flag_test_and_set_explicit(&queue_lock, std::memory_order_acquire)) {
    }
}

static void unlock() {
    std::atomic_flag_clear_explicit(&queue_lock, std::memory_order_release);
}

static void push(const InitialLightingEntry *entry) {
    lock();
    u32 next = (tail + 1) % QUEUE_CAPACITY;
    if (next != head) {
        queue[tail] = *entry;
        tail = next;
    }
    unlock();
}

static int pop(InitialLightingEntry *entry) {
    lock();
    int found = head != tail;
    if (found) {
        *entry = queue[head];
        head = (head + 1) % QUEUE_CAPACITY;
    }
    unlock();
    return found;
}

void initial_lighting_neighbors_register(void *dimension) {
    lock();
    for (u32 i = 0; i < MAX_DIMENSIONS; i++) {
        if (!dimensions[i]) {
            dimensions[i] = dimension;
            break;
        }
    }
    unlock();
}

static int registered(const void *dimension) {
    for (u32 i = 0; i < MAX_DIMENSIONS; i++) {
        if (dimension && dimensions[i] == dimension) {
            return 1;
        }
    }
    return 0;
}

static u32 state_of(const u8 *chunk) {
    return *reinterpret_cast<const u32 *>(chunk + CHUNK_STATE);
}

static u32 section_hash(const u8 *chunk, u32 index) {
    const u8 *section = reinterpret_cast<const u8 *>(level_chunk_subchunk(chunk, index));
    const u32 *light = section ? *reinterpret_cast<const u32 *const *>(section + SECTION_LIGHT) : nullptr;
    if (!light) {
        return section ? 1u : 0u;
    }
    u32 hash = 2166136261u;
    for (u32 i = 0; i < SECTION_CELLS / 4; i++) {
        hash = (hash ^ light[i]) * 16777619u;
    }
    return hash | 2u;
}

using InitialLightingFn = int (*)(void *, void *);
using GetExistingChunkFn = void *(*)(void *, const int *);

static int generate_original_lighting(u8 *chunk, void *source) {
    void **methods = *static_cast<void ***>(source);
    int cx = *reinterpret_cast<const int *>(chunk + CHUNK_X);
    int cz = *reinterpret_cast<const int *>(chunk + CHUNK_Z);
    void *dimension = *reinterpret_cast<void **>(chunk + CHUNK_DIMENSION);
    const u8 *neighbors[8];
    u32 counts[8];
    u32 hashes[8][MAX_SECTIONS];
    u32 found = 0;
    for (int dz = -1; dz <= 1; dz++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) {
                continue;
            }
            int position[2] = {cx + dx, cz + dz};
            const u8 *neighbor = static_cast<const u8 *>(
                reinterpret_cast<GetExistingChunkFn>(methods[SOURCE_GET_EXISTING_CHUNK])(source, position));
            if (!neighbor || state_of(neighbor) < CHUNK_FINISHED) {
                continue;
            }
            neighbors[found] = neighbor;
            counts[found] = level_chunk_subchunk_count(neighbor);
            for (u32 s = 0; s < counts[found]; s++) {
                hashes[found][s] = section_hash(neighbor, s);
            }
            found++;
        }
    }
    int result = reinterpret_cast<InitialLightingFn>(lighting_hook.trampoline)(chunk, source);
    if (!result) {
        return result;
    }
    for (u32 i = 0; i < found; i++) {
        u32 count = level_chunk_subchunk_count(neighbors[i]);
        for (u32 s = 0; s < count; s++) {
            if (s < counts[i] && section_hash(neighbors[i], s) == hashes[i][s]) {
                continue;
            }
            InitialLightingEntry entry = {dimension,
                                          ENTRY_NOTIFY,
                                          *reinterpret_cast<const int *>(neighbors[i] + CHUNK_X),
                                          static_cast<int>(s),
                                          *reinterpret_cast<const int *>(neighbors[i] + CHUNK_Z),
                                          0};
            push(&entry);
        }
    }
    InitialLightingEntry check = {dimension, ENTRY_CHECK, cx, 0, cz, 0};
    push(&check);
    return result;
}

struct Cell {
    u8 sky, block, opacity;
};

static Cell cell_at(const u8 *chunk, int lx, int y, int lz) {
    const u8 *section = reinterpret_cast<const u8 *>(level_chunk_subchunk(chunk, static_cast<u32>(y) >> 4));
    Cell cell;
    if (!section) {
        cell.sky = chunk[CHUNK_DEFAULT_SKY];
        cell.block = chunk[CHUNK_DEFAULT_BLOCK];
        cell.opacity =
            reinterpret_cast<const u8 *>(SEAM_Block_mLightBlock)[*reinterpret_cast<const u8 *>(SEAM_BlockID_air)];
        return cell;
    }
    u32 index = (static_cast<u32>(lx) << 8) | (static_cast<u32>(lz) << 4) | (static_cast<u32>(y) & 15u);
    const u8 *light = *reinterpret_cast<const u8 *const *>(section + SECTION_LIGHT);
    u8 packed = light ? light[index] : *reinterpret_cast<const u8 *>(SEAM_SubChunk_defaultLightingByte);
    cell.sky = packed >> 4;
    cell.block = packed & 15u;
    cell.opacity = reinterpret_cast<const u8 *>(SEAM_Block_mLightBlock)[section[index]];
    return cell;
}

/* a transparent cell holds at least the light of its brighter horizontal
   neighbor minus its own attenuation (at least one level) */
static int too_dark(Cell cell, Cell from) {
    if (cell.opacity >= MAX_LIGHT) {
        return 0;
    }
    int loss = cell.opacity ? cell.opacity : 1;
    return static_cast<int>(from.sky) - loss > static_cast<int>(cell.sky) ||
           static_cast<int>(from.block) - loss > static_cast<int>(cell.block);
}

using QueueRelightFn = void (*)(void *, const int *);

static void check_side(void *manager, const u8 *chunk, const u8 *neighbor, int side) {
    /* side: 0 -x, 1 +x, 2 -z, 3 +z */
    u32 seeds = 0;
    int base_x = *reinterpret_cast<const int *>(chunk + CHUNK_X) * 16;
    int base_z = *reinterpret_cast<const int *>(chunk + CHUNK_Z) * 16;
    const short *heights = reinterpret_cast<const short *>(chunk + CHUNK_HEIGHTMAP);
    const short *neighbor_heights = reinterpret_cast<const short *>(neighbor + CHUNK_HEIGHTMAP);
    u32 sections = level_chunk_subchunk_count(chunk);
    u32 neighbor_sections = level_chunk_subchunk_count(neighbor);
    int top = static_cast<int>(sections > neighbor_sections ? sections : neighbor_sections) * 16;
    for (int along = 0; along < 16 && seeds < SEEDS_PER_SIDE; along++) {
        int lx;
        if (side == 0) {
            lx = 0;
        } else {
            if (side == 1) {
                lx = 15;
            } else {
                lx = along;
            }
        }
        int lz;
        if (side == 2) {
            lz = 0;
        } else {
            if (side == 3) {
                lz = 15;
            } else {
                lz = along;
            }
        }
        int nx;
        if (side == 0) {
            nx = 15;
        } else {
            if (side == 1) {
                nx = 0;
            } else {
                nx = along;
            }
        }
        int nz;
        if (side == 2) {
            nz = 15;
        } else {
            if (side == 3) {
                nz = 0;
            } else {
                nz = along;
            }
        }
        int height = heights[lx + lz * 16];
        int neighbor_height = neighbor_heights[nx + nz * 16];
        int limit = height > neighbor_height ? height : neighbor_height;
        if (limit > top) {
            limit = top;
        }
        for (int y = 0; y < limit && seeds < SEEDS_PER_SIDE; y++) {
            Cell here = cell_at(chunk, lx, y, lz);
            Cell there = cell_at(neighbor, nx, y, nz);
            int position[3];
            if (too_dark(here, there)) {
                position[0] = base_x + lx;
                position[1] = y;
                position[2] = base_z + lz;
            } else if (too_dark(there, here)) {
                position[0] = base_x + (side == 0 ? -1 : side == 1 ? 16 : lx);
                position[1] = y;
                position[2] = base_z + (side == 2 ? -1 : side == 3 ? 16 : lz);
            } else {
                continue;
            }
            reinterpret_cast<QueueRelightFn>(SEAM_RuntimeLightingManager_queueBlockForRelighting)(manager, position);
            seeds++;
            /* one seed relights the whole connected pocket, so skip ahead */
            y += 3;
        }
    }
}

using GetChunkFn = void *(*)(void *, const int *);
using FireBrightnessFn = void (*)(void *, const int *);

static const u8 *finished_chunk(void *source, int x, int z) {
    int position[2] = {x, z};
    const u8 *chunk = static_cast<const u8 *>(reinterpret_cast<GetChunkFn>(SEAM_GetLevelChunk)(source, position));
    return chunk && state_of(chunk) >= CHUNK_FINISHED ? chunk : nullptr;
}

static void drain() {
    InitialLightingEntry retry[DRAIN_PER_FRAME];
    u32 retries = 0;
    InitialLightingEntry entry;
    for (u32 n = 0; n < DRAIN_PER_FRAME && pop(&entry); n++) {
        if (!registered(entry.dimension)) {
            continue;
        }
        void *source = *reinterpret_cast<void **>(static_cast<u8 *>(entry.dimension) + DIMENSION_BLOCK_SOURCE);
        if (!source) {
            continue;
        }
        if (entry.kind == ENTRY_NOTIFY) {
            int center[3] = {entry.x * 16 + 8, entry.y * 16 + 8, entry.z * 16 + 8};
            reinterpret_cast<FireBrightnessFn>(SEAM_BlockSource_fireBrightnessChanged)(source, center);
            continue;
        }
        void *manager = *reinterpret_cast<void **>(static_cast<u8 *>(entry.dimension) + DIMENSION_RELIGHTING);
        const u8 *chunk = manager ? finished_chunk(source, entry.x, entry.z) : nullptr;
        if (!chunk) {
            if (manager && ++entry.waited < CHECK_WAIT_FRAMES) {
                retry[retries++] = entry;
            }
            continue;
        }
        static const int offsets[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        for (int side = 0; side < 4; side++) {
            const u8 *neighbor = finished_chunk(source, entry.x + offsets[side][0], entry.z + offsets[side][1]);
            if (neighbor) {
                check_side(manager, chunk, neighbor, side);
            }
        }
    }
    for (u32 i = 0; i < retries; i++) {
        push(&retry[i]);
    }
}

using FrameFn = int (*)(void *, const float *, void *, int);

static int frame(void *builder, const float *camera, void *context, int immediate) {
    int result = reinterpret_cast<FrameFn>(frame_hook.trampoline)(builder, camera, context, immediate);
    drain();
    return result;
}

using DestructFn = void *(*)(void *);

static void *destruct_manager(void *manager) {
    void *dimension = *reinterpret_cast<void **>(static_cast<u8 *>(manager) + MANAGER_DIMENSION);
    lock();
    for (u32 i = 0; i < MAX_DIMENSIONS; i++) {
        if (dimensions[i] == dimension) {
            dimensions[i] = nullptr;
        }
    }
    for (u32 i = head; i != tail; i = (i + 1) % QUEUE_CAPACITY) {
        if (queue[i].dimension == dimension) {
            queue[i].dimension = nullptr;
        }
    }
    unlock();
    return (reinterpret_cast<DestructFn>(destruct_hook.trampoline))(manager);
}

int initial_lighting_neighbors_install() {
    int result = hook_install_layer_pair(&lighting_hook, SEAM_LevelChunk_generateOriginalLighting,
                                         generate_original_lighting, 0xE92D41F0u, 0xE1A06000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&destruct_hook, SEAM_RuntimeLightingManager_destruct, destruct_manager,
                                     0xE92D4030u, 0xE2804034u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&frame_hook, SEAM_LevelBuilder_scheduleChunksForBuildAndCull, frame, 0xE92D4FFFu,
                                   0xE1A04000u);
}
