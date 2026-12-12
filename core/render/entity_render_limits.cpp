#include "game_views.h"
#include "entity_render_limits.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../settings/video_settings.h"
#include "../util/string_util.h"

struct EntityRenderVector {
    float x, y, z;
};

enum {
    CULL_NEAR_BLOCKS = 8,
    RAYS_PER_FRAME = 6,
    FRAME_MS = 16,
    RECHECK_MS = 333,
    MAX_RAY_STEPS = 160,
    CACHE_SIZE = 64
};

enum {
    SYNCHED_SCALE_ID = 39,
    SYNCHED_TYPE_FLOAT = 3,
    SYNCHED_ITEM_TYPE = 0x4,
    SYNCHED_ITEM_VALUE = 0xC
};

/* SynchedEntityData starts with a vector of DataItem pointers indexed by id */
static int invisible_scale(const void *entity) {
    const u8 *const *const *items =
        reinterpret_cast<const u8 *const *const *>(static_cast<const EntityView *>(entity)->synched_data);
    const u8 *const *begin = items[0];
    const u8 *const *end = items[1];
    if (!begin || end - begin <= SYNCHED_SCALE_ID) {
        return 0;
    }
    const u8 *item = begin[SYNCHED_SCALE_ID];
    if (!item || item[SYNCHED_ITEM_TYPE] != SYNCHED_TYPE_FLOAT) {
        return 0;
    }
    float scale;
    cp(&scale, item + SYNCHED_ITEM_VALUE, sizeof(scale));
    return scale < 0.01f;
}

struct OcclusionEntry {
    const void *entity;
    u32 checked_ms;
    int visible;
};

constinit static OcclusionEntry cache[CACHE_SIZE]{};
constinit static u32 budget_ms{};
constinit static unsigned rays_left{};

static int opaque(void *region, const int *position) {
    const u8 *block = reinterpret_cast<const u8 *(*)(void *, const int *)>(SEAM_BlockSource_getBlock)(region, position);
    return block && reinterpret_cast<const s8 *>(SEAM_Block_solidById)[block[4]] != 0;
}

/* the Amanatides-Woo voxel walk tests cells between the camera and the entity's middle */
static int line_clear(void *region, EntityRenderVector from, EntityRenderVector to) {
    int cell[3] = {fast_floor(from.x), fast_floor(from.y), fast_floor(from.z)};
    const int end[3] = {fast_floor(to.x), fast_floor(to.y), fast_floor(to.z)};
    const float start[3] = {from.x, from.y, from.z};
    const float delta[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
    int step[3];
    float next[3], advance[3];
    for (int axis = 0; axis < 3; axis++) {
        if (delta[axis] > 0.0f) {
            step[axis] = 1;
            advance[axis] = 1.0f / delta[axis];
            next[axis] = (static_cast<float>(cell[axis]) + 1.0f - start[axis]) * advance[axis];
        } else if (delta[axis] < 0.0f) {
            step[axis] = -1;
            advance[axis] = -1.0f / delta[axis];
            next[axis] = (start[axis] - static_cast<float>(cell[axis])) * advance[axis];
        } else {
            step[axis] = 0;
            advance[axis] = 0.0f;
            next[axis] = 2.0f;
        }
    }
    for (int steps = 0; steps < MAX_RAY_STEPS; steps++) {
        int axis;
        if (next[0] < next[1]) {
            if (next[0] < next[2]) {
                axis = 0;
            } else {
                axis = 2;
            }
        } else {
            if (next[1] < next[2]) {
                axis = 1;
            } else {
                axis = 2;
            }
        }
        if (next[axis] > 1.0f) {
            return 1;
        }
        cell[axis] += step[axis];
        next[axis] += advance[axis];
        if (cell[0] == end[0] && cell[1] == end[1] && cell[2] == end[2]) {
            return 1;
        }
        if (opaque(region, cell)) {
            return 0;
        }
    }
    return 1;
}

static int occluded(const void *entity, EntityRenderVector camera, EntityRenderVector target, u32 now) {
    OcclusionEntry *entry = &cache[(reinterpret_cast<u32>(entity) >> 4) % CACHE_SIZE];
    int known = entry->entity == entity;
    if (known && now - entry->checked_ms < RECHECK_MS) {
        return !entry->visible;
    }
    if (now - budget_ms >= FRAME_MS) {
        budget_ms = now;
        rays_left = RAYS_PER_FRAME;
    }
    if (!rays_left) {
        return known && !entry->visible;
    }
    --rays_left;
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(s->host.minecraft_game);
    void *region = player ? static_cast<EntityView *>(player)->region : nullptr;
    entry->entity = entity;
    entry->checked_ms = now;
    entry->visible = !region || line_clear(region, camera, target);
    return !entry->visible;
}

/* replaces renderQueuedEntities' draw of each queued world entity, GUI
   previews and block-entity renderers use other calls and stay unaffected */
static void render_entity(void *dispatcher, void *entity, float a) {
    /* server holograms are players shrunk out of sight, their name tags are drawn
       by a separate pass so the model can be skipped */
    if (invisible_scale(entity)) {
        return;
    }
    const float *position = static_cast<const EntityView *>(entity)->position;
    EntityRenderVector camera =
        reinterpret_cast<EntityRenderVector (*)()>(SEAM_BlockEntityRenderDispatcher_getCameraPosition)();
    EntityRenderVector target = {position[0], position[1] + 0.5f, position[2]};
    float dx = target.x - camera.x;
    float dy = target.y - camera.y;
    float dz = target.z - camera.z;
    float distance_sq = dx * dx + dy * dy + dz * dz;
    int limit = video_settings_get(VIDEO_ENTITY_DISTANCE);
    if (limit < VIDEO_ENTITY_DISTANCE_UNLIMITED && distance_sq > static_cast<float>(limit * limit)) {
        return;
    }
    if (distance_sq > static_cast<float>(CULL_NEAR_BLOCKS * CULL_NEAR_BLOCKS) &&
        occluded(entity, camera, target, reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)())) {
        return;
    }
    reinterpret_cast<void (*)(void *, void *, float)>(SEAM_EntityRenderDispatcher_renderEntityAtPosition)(dispatcher,
                                                                                                          entity, a);
}

int entity_render_limits_install() {
    return hook_manager_patch_call(SEAM_LevelRendererCamera_renderEntityCall, 0xEB020E03u,
                                   reinterpret_cast<u32>(render_entity));
}
