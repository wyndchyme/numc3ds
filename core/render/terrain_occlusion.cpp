#include <atomic>
#include "terrain_occlusion.h"
#include "terrain_occlusion_bounds.h"
#include "voxel_occlusion.h"
#include "terrain_draw_order.h"
#include "terrain_mesh_culling.h"
#include "render_camera_view.h"
#include "../game_views.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"
#include "../util/console_model.h"

enum {
    SECTION_RECORDS = 256,
    SECTION_SIDE = 16,
    CAMERA_SECTION_HEIGHT = 0x26C,
    CAMERA_QUEUES = 0x3C,
    QUEUE_COUNT = 13,
    MIN_CANDIDATES = 64,
    PROBE_INTERVAL = 64,
    OLD_PROBES = 512,
    NEW_PROBES = 2048,
    CHUNK_POSITION = 8,
    CHUNK_PUBLISHED = 0xD4,
    CHUNK_STATE = 0xD8,
    CHUNK_CLEAN = 3,
    CHUNK_MESH = 0x6C,
    CHUNK_FACE_MASK = 0x3E0,
    CHUNK_FACE_RANGES = 0x1B0,
    LAYER_OPAQUE = 3,
    LAYER_OPAQUE_SEASONS = 7,
    FACE_DOWN = 0,
    FACE_UP = 1,
    FACE_NORTH = 2,
    FACE_SOUTH = 3,
    FACE_WEST = 4,
    FACE_EAST = 5,
};

struct SectionRecord {
    const u8 *chunk;
    int position[3];
    unsigned frame, revision;
    u8 opaque_faces, seasonal_faces, tested, hidden;
};

using DrawLayer = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, const void *, double);
using EmitFaces = void (*)(void *, int, int, void *, void *, void *);

constinit static SectionRecord sections[SECTION_RECORDS]{};
constinit static NuMC3DS_Hook pre_render{}, draw_layer{}, emit_faces{}, dirty{};
constinit static void *source{};
constinit static float eye[3]{};
constinit static std::atomic<u32> revision{};
constinit static unsigned frame{}, budget{}, next_probe{}, attempted{}, hidden{};
constinit static int admitted{}, profitable{};

static unsigned section_index(const int *position) {
    unsigned x = static_cast<unsigned>(position[0] >> 4);
    unsigned y = static_cast<unsigned>(position[1] >> 4);
    unsigned z = static_cast<unsigned>(position[2] >> 4);
    return (x * 73856093u ^ y * 19349663u ^ z * 83492791u) & (SECTION_RECORDS - 1);
}

static int same_section(const int *a, const int *b) {
    return (a[0] >> 4) == (b[0] >> 4) && (a[1] >> 4) == (b[1] >> 4) && (a[2] >> 4) == (b[2] >> 4);
}

static SectionRecord *record_for(void *chunk) {
    const int *position = reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_POSITION);
    SectionRecord *record = &sections[section_index(position)];
    unsigned current_revision = std::atomic_load_explicit(&revision, std::memory_order_relaxed);
    if (record->frame != frame || record->revision != current_revision || record->chunk != chunk ||
        !same_section(record->position, position)) {
        *record = (SectionRecord){.chunk = static_cast<const u8 *>(chunk),
                                  .position = {},
                                  .frame = frame,
                                  .revision = current_revision,
                                  .opaque_faces = {},
                                  .seasonal_faces = {},
                                  .tested = {},
                                  .hidden = {}};
        for (unsigned axis = 0; axis < 3; axis++) {
            record->position[axis] = position[axis];
        }
    }
    return record;
}

static const SectionRecord *drawn_section(const int *position) {
    const SectionRecord *record = &sections[section_index(position)];
    if (record->frame != frame || record->revision != std::atomic_load_explicit(&revision, std::memory_order_relaxed) ||
        !record->chunk || !same_section(record->position, position) || !record->chunk[CHUNK_PUBLISHED] ||
        std::atomic_load_explicit(reinterpret_cast<const std::atomic<u32> *>(record->chunk + CHUNK_STATE),
                                  std::memory_order_relaxed) != CHUNK_CLEAN ||
        !same_section(reinterpret_cast<const int *>(record->chunk + CHUNK_POSITION), position)) {
        return nullptr;
    }
    return record;
}

static int exposed_opaque_face(void *context, const int *position, const int *front) {
    const SectionRecord *record = drawn_section(position);
    if (!record || (!same_section(position, front) && !drawn_section(front))) {
        return 0;
    }
    int face;
    if (front[0] != position[0]) {
        face = front[0] < position[0] ? FACE_WEST : FACE_EAST;
    } else if (front[1] != position[1]) {
        face = front[1] < position[1] ? FACE_DOWN : FACE_UP;
    } else {
        face = front[2] < position[2] ? FACE_NORTH : FACE_SOUTH;
    }
    if (!((record->opaque_faces | record->seasonal_faces) & (1u << face))) {
        return 0;
    }
    const u8 *block =
        reinterpret_cast<const u8 *(*)(void *, const int *)>(SEAM_BlockSource_getBlock)(context, position);
    if (!block || !reinterpret_cast<int (*)(const void *)>(SEAM_Block_isOpaque)(block) ||
        !reinterpret_cast<int (*)(const void *)>(SEAM_Block_isUnitCubeOccluder)(block)) {
        return 0;
    }
    u8 faces = block[0x12] == LAYER_OPAQUE           ? record->opaque_faces
               : block[0x12] == LAYER_OPAQUE_SEASONS ? record->seasonal_faces
                                                     : 0;
    if (!(faces & (1u << face))) {
        return 0;
    }
    const u8 *neighbor =
        reinterpret_cast<const u8 *(*)(void *, const int *)>(SEAM_BlockSource_getBlock)(context, front);
    return neighbor == *reinterpret_cast<const u8 *const *>(SEAM_BlockTessellatorCache_airBlock) &&
           drawn_section(position);
}

void terrain_occlusion_invalidate() {
    source = nullptr;
    admitted = 0;
    std::atomic_fetch_add_explicit(&revision, 1, std::memory_order_relaxed);
    terrain_occlusion_bounds_invalidate();
}

static void prepare_frame(void *camera, void *context, void *parameters) {
    if (attempted) {
        profitable = hidden >= (attempted + 1) / 2;
    }
    source = nullptr;
    admitted = 0;
    attempted = hidden = 0;
    reinterpret_cast<void (*)(void *, void *, void *)>(pre_render.trampoline)(camera, context, parameters);
    terrain_draw_order_prepare(camera);
    terrain_mesh_culling_prepare(camera);
    if (!++frame) {
        zero(sections, sizeof(sections));
        frame = 1;
        next_probe = 0;
    }
    if (*reinterpret_cast<const int *>(static_cast<const u8 *>(camera) + CAMERA_SECTION_HEIGHT) != SECTION_SIDE) {
        return;
    }
    unsigned candidates = 0;
    for (unsigned i = 0; i < QUEUE_COUNT; i++) {
        const unsigned *queue =
            reinterpret_cast<const unsigned *>(static_cast<const u8 *>(camera) + CAMERA_QUEUES + i * 12);
        if (queue[1] >= queue[0]) {
            unsigned count = (queue[1] - queue[0]) / sizeof(void *);
            if (count >= MIN_CANDIDATES - candidates) {
                candidates = MIN_CANDIDATES;
                break;
            }
            candidates += count;
        }
    }
    if (candidates < MIN_CANDIDATES || (!profitable && frame < next_probe)) {
        return;
    }
    next_probe = frame + PROBE_INTERVAL;
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(s->host.minecraft_game);
    if (!player) {
        return;
    }
    source = static_cast<EntityView *>(player)->region;
    cp(eye, render_camera_culling_position(camera), sizeof(eye));
    budget = console_is_old3ds() ? OLD_PROBES : NEW_PROBES;
    admitted = source != nullptr;
}

[[gnu::pcs("aapcs-vfp")]] static void draw_chunk(void *chunk, const void *pass, double time) {
    if (admitted && source) {
        SectionRecord *record = record_for(chunk);
        if (!record->tested && budget) {
            float low[3], high[3];
            if (terrain_occlusion_bounds_get(chunk, low, high)) {
                unsigned before = std::atomic_load_explicit(&revision, std::memory_order_relaxed);
                int result = voxel_occlusion_hides_box(&budget, eye, low, high, exposed_opaque_face, source);
                record = record_for(chunk);
                record->hidden = result && before == std::atomic_load_explicit(&revision, std::memory_order_relaxed);
                record->tested = 1;
                attempted++;
                hidden += record->hidden;
            }
        }
        if (record->tested && record->hidden) {
            return;
        }
    }
    reinterpret_cast<DrawLayer>(draw_layer.trampoline)(chunk, pass, time);
}

static void emit_chunk_faces(void *chunk, int layer, int fog, void *material, void *texture, void *second_texture) {
    reinterpret_cast<EmitFaces>(emit_faces.trampoline)(chunk, layer, fog, material, texture, second_texture);
    if (!admitted || (layer != LAYER_OPAQUE && layer != LAYER_OPAQUE_SEASONS) ||
        !reinterpret_cast<int (*)(const void *)>(SEAM_Mesh_isReadyToRender)(static_cast<const u8 *>(chunk) +
                                                                            CHUNK_MESH)) {
        return;
    }
    unsigned visible = *reinterpret_cast<const unsigned *>(static_cast<const u8 *>(chunk) + CHUNK_FACE_MASK);
    u8 mask = 0;
    for (unsigned face = 0; face < 6; face++) {
        const int *range =
            reinterpret_cast<const int *>(static_cast<const u8 *>(chunk) + CHUNK_FACE_RANGES + layer * 0x38 + face * 8);
        if ((visible & (1u << face)) && range[1] > 0) {
            mask |= static_cast<u8>(1u << face);
        }
    }
    SectionRecord *record = record_for(chunk);
    if (layer == LAYER_OPAQUE) {
        record->opaque_faces |= mask;
    } else {
        record->seasonal_faces |= mask;
    }
}

static void mark_dirty(void *chunk, const void *timestamp, int immediate) {
    std::atomic_fetch_add_explicit(&revision, 1, std::memory_order_relaxed);
    reinterpret_cast<void (*)(void *, const void *, int)>(dirty.trampoline)(chunk, timestamp, immediate);
}

int terrain_occlusion_install() {
    int result = terrain_occlusion_bounds_install();
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&pre_render, SEAM_LevelRendererCamera_preRenderUpdate, prepare_frame, 0xE92D4FF0u,
                                     0xE1A06002u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&draw_layer, SEAM_RenderChunk_drawLayer, draw_chunk, 0xE92D41F0u, 0xE1A04001u);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&emit_faces, SEAM_RenderChunk_emitFaces, emit_chunk_faces, 0xE92D4FF0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&dirty, SEAM_RenderChunk_markDirty, mark_dirty, 0xE92D4038u, 0xE1A04000u);
}
