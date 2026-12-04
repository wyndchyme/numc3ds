#include "game_views.h"
#include "entity_fast.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../util/math_util.h"

enum {
    ENTITY_HITBOX_STRIDE = 0x1C,
};

enum {
    PATH_NAVIGATION_VTBL_FOLLOW_RANGE = 8,
};

constinit static NuMC3DS_Hook entity_hooks[5]{};

int entity_intersects_fast(const void *self, const float *min, const float *max) {
    const float *bb = static_cast<const EntityView *>(self)->bounds;
    if (max[0] <= bb[0] || min[0] >= bb[3]) {
        return 0;
    }
    if (max[1] <= bb[1] || min[1] >= bb[4]) {
        return 0;
    }
    if (max[2] <= bb[2] || min[2] >= bb[5]) {
        return 0;
    }
    return 1;
}

float entity_distance_to_vec3_sq_fast(const void *self, const float *pos) {
    const float *spos = static_cast<const EntityView *>(self)->position;
    float dx = spos[0] - pos[0];
    float dy = spos[1] - pos[1];
    float dz = spos[2] - pos[2];
    return dx * dx + dy * dy + dz * dz;
}

float entity_distance_to_entity_sq_fast(const void *self, const void *other) {
    const float *spos = static_cast<const EntityView *>(self)->position;
    const float *opos = static_cast<const EntityView *>(other)->position;
    float dx = spos[0] - opos[0];
    float dy = spos[1] - opos[1];
    float dz = spos[2] - opos[2];
    return dx * dx + dy * dy + dz * dz;
}

void entity_turn_fast(void *self, const float *rot, int slow) {
    float *fself = static_cast<EntityView *>(self)->rotation;
    float scale = slow ? 0.15f : 1.0f;
    float prev_pitch = fself[0];
    float prev_yaw = fself[1];
    float new_yaw = prev_yaw + rot[1] * scale;
    float new_pitch = prev_pitch - rot[0] * scale;

    if (new_pitch < -90.0f) {
        new_pitch = -90.0f;
    }
    if (new_pitch > 90.0f) {
        new_pitch = 90.0f;
    }

    fself[0] = new_pitch;
    fself[1] = new_yaw;
    fself[2] += (new_pitch - prev_pitch);
    fself[3] += (new_yaw - prev_yaw);
}

void entity_sub_hit_fast(void *self, const float *point, const float *inflation) {
    const float *begin = static_cast<const EntityView *>(self)->hitboxes_begin;
    const float *end = static_cast<const EntityView *>(self)->hitboxes_end;
    float px = point[0];
    float py = point[1];
    float pz = point[2];
    float ix = inflation[0];
    float iy = inflation[1];
    float iz = inflation[2];

    while (begin < end) {
        float min_x = begin[0] - ix;
        float max_x = begin[3] + ix;
        if (px > min_x && px < max_x) {
            float min_y = begin[1] - iy;
            float max_y = begin[4] + iy;
            if (py > min_y && py < max_y) {
                float min_z = begin[2] - iz;
                float max_z = begin[5] + iz;
                if (pz > min_z && pz < max_z) {
                    static_cast<EntityView *>(self)->selected_hitbox = begin;
                }
            }
        }
        begin = reinterpret_cast<const float *>(reinterpret_cast<const char *>(begin) + ENTITY_HITBOX_STRIDE);
    }
}

using NavPathFn = void *(*)(void *result_ptr, void *nav, void *target);

static void *path_navigation_can_update_path_fast(void *result_ptr, void *nav, void *target_entity) {
    if (!result_ptr) {
        return nullptr;
    }
    if (!nav || !target_entity) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }
    void *mob = *reinterpret_cast<void **>(static_cast<char *>(nav) + 4);
    if (!mob) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }

    void **nav_vtable = *static_cast<void ***>(nav);
    float follow_range = reinterpret_cast<float (*)(void *)>(nav_vtable[PATH_NAVIGATION_VTBL_FOLLOW_RANGE])(nav);
    float max_dist_sq = follow_range * follow_range;
    float dist_sq = entity_distance_to_entity_sq_fast(mob, target_entity);

    if (dist_sq > max_dist_sq) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }

    return (reinterpret_cast<NavPathFn>(entity_hooks[3].trampoline))(result_ptr, nav, target_entity);
}

static void *path_navigation_create_path_fast(void *result_ptr, void *nav, const float *target_pos) {
    if (!result_ptr) {
        return nullptr;
    }
    if (!nav || !target_pos) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }
    void *mob = *reinterpret_cast<void **>(static_cast<char *>(nav) + 4);
    if (!mob) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }

    void **nav_vtable = *static_cast<void ***>(nav);
    float follow_range = reinterpret_cast<float (*)(void *)>(nav_vtable[PATH_NAVIGATION_VTBL_FOLLOW_RANGE])(nav);
    float max_dist_sq = follow_range * follow_range;
    float dist_sq = entity_distance_to_vec3_sq_fast(mob, target_pos);

    if (dist_sq > max_dist_sq) {
        *static_cast<void **>(result_ptr) = nullptr;
        return result_ptr;
    }

    return (reinterpret_cast<NavPathFn>(entity_hooks[4].trampoline))(result_ptr, nav, const_cast<float *>(target_pos));
}

int entity_fast_install_hooks() {
    static const u32 targets[5] = {SEAM_Entity_intersects, SEAM_Entity_subHit, SEAM_Entity_turn,
                                   SEAM_PathNavigation_canUpdatePath, SEAM_PathNavigation_createPath};

    static const u32 expected[5][2] = {{0xE92D4010u, 0xE24DD020u},
                                       {0xE92D41F0u, 0xE1A05000u},
                                       {0xED900A7Du, 0xE3520000u},
                                       {0xE92D40F0u, 0xE1A05000u},
                                       {0xE92D41F0u, 0xE1A04001u}};

    u32 replacements[5];

    replacements[0] = reinterpret_cast<u32>(entity_intersects_fast);
    replacements[1] = reinterpret_cast<u32>(entity_sub_hit_fast);
    replacements[2] = reinterpret_cast<u32>(entity_turn_fast);
    replacements[3] = reinterpret_cast<u32>(path_navigation_can_update_path_fast);
    replacements[4] = reinterpret_cast<u32>(path_navigation_create_path_fast);

    for (u32 i = 0; i < 5; i++) {
        entity_hooks[i].target = targets[i];
        entity_hooks[i].replacement = replacements[i];
        entity_hooks[i].expected[0] = expected[i][0];
        entity_hooks[i].expected[1] = expected[i][1];
        if (s->host.install_hook(&entity_hooks[i])) {
            return -80 - static_cast<int>(i);
        }
    }
    return 0;
}
