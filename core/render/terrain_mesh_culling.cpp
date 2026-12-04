#include "terrain_mesh_culling.h"
#include "terrain_occlusion_bounds.h"
#include "render_camera_view.h"
#include "../seams.h"

enum {
    CAMERA_BUILDER = 0x37C,
    BUILDER_SECOND_FRUSTUM = 0x19,
    BUILDER_FRUSTUM = 0x1C,
    BUILDER_SECOND_PLANES = 0x428,
    BUILDER_ORIGIN = 0x41C,
    BUILDER_SECOND_ORIGIN = 0x828,
    PLANE_STRIDE = 0x40,
    CHUNK_POSITION = 8,
    MATERIAL_STRIDE = 12,
    MATERIAL_OPAQUE = 0,
    MATERIAL_OPAQUE_SEASONS = 2,
    MATERIAL_FAR = 10,
};

static const float BACK_FACE_MARGIN = 0.5f;

constinit static float planes[2][5][4]{}, origins[2][3]{};
constinit static float eye[3]{};
constinit static float normal_lengths[2][5]{};
constinit static unsigned corners[2][5]{};
constinit static unsigned frustums{};
constinit static unsigned revision{}, era{};
constinit static int eyes_valid{};

static int culls_back_faces(const void *material) {
    const unsigned char *table = reinterpret_cast<const unsigned char *>(SEAM_RenderChunk_passMaterials);
    return material == table + MATERIAL_OPAQUE * MATERIAL_STRIDE ||
           material == table + MATERIAL_OPAQUE_SEASONS * MATERIAL_STRIDE ||
           material == table + MATERIAL_FAR * MATERIAL_STRIDE ||
           material == reinterpret_cast<const void *>(SEAM_RenderChunk_fadingInMaterial);
}

void terrain_mesh_culling_prepare(const void *camera) {
    const unsigned char *builder = static_cast<const unsigned char *>(camera) + CAMERA_BUILDER;
    unsigned count = builder[BUILDER_SECOND_FRUSTUM] ? 2 : 1;
    int changed = count != frustums;
    frustums = 0;
    const float *position = render_camera_culling_position(camera);
    eyes_valid = 1;
    for (unsigned axis = 0; axis < 3; axis++) {
        eye[axis] = position[axis];
        eyes_valid &= __builtin_isfinite(position[axis]);
    }
    for (unsigned view = 0; view < count; view++) {
        unsigned plane_offset = view ? BUILDER_SECOND_PLANES : BUILDER_FRUSTUM;
        unsigned origin_offset = view ? BUILDER_SECOND_ORIGIN : BUILDER_ORIGIN;
        const float *origin = reinterpret_cast<const float *>(builder + origin_offset);
        for (unsigned axis = 0; axis < 3; axis++) {
            if (!__builtin_isfinite(origin[axis])) {
                return;
            }
            changed |= origins[view][axis] != origin[axis];
            origins[view][axis] = origin[axis];
        }
        for (unsigned plane = 0; plane < 5; plane++) {
            const float *source = reinterpret_cast<const float *>(builder + plane_offset + plane * PLANE_STRIDE);
            for (unsigned axis = 0; axis < 4; axis++) {
                if (!__builtin_isfinite(source[axis])) {
                    return;
                }
                changed |= planes[view][plane][axis] != source[axis];
                planes[view][plane][axis] = source[axis];
            }
            normal_lengths[view][plane] =
                __builtin_fabsf(source[0]) + __builtin_fabsf(source[1]) + __builtin_fabsf(source[2]);
            corners[view][plane] = (source[0] > 0.0f) | ((source[1] > 0.0f) << 1) | ((source[2] > 0.0f) << 2);
        }
    }
    frustums = count;
    if (changed && !++revision) {
        ++era;
    }
}

int terrain_mesh_culling_begin(const void *chunk, unsigned layer, const void *material, TerrainMeshCull *out) {
    if (!frustums) {
        return 0;
    }
    out->clusters = terrain_occlusion_bounds_clusters(chunk, &out->indices);
    if (!out->clusters) {
        return 0;
    }
    out->fine = terrain_mesh_clusters_fine(out->clusters);
    out->visibility = terrain_mesh_clusters_visibility(out->clusters);
    out->revision = revision;
    out->era = era;
    out->fine_count = out->indices / TERRAIN_FINE_INDICES + (out->indices % TERRAIN_FINE_INDICES != 0);
    const int *position = reinterpret_cast<const int *>(static_cast<const unsigned char *>(chunk) + CHUNK_POSITION);
    out->frustums = frustums;
    out->margin_index = layer == 4 || layer == 9;
    out->margin = out->margin_index ? 1.01f : 0.01f;
    out->back_faces = eyes_valid && culls_back_faces(material);
    out->planes_ready = false;
    for (unsigned axis = 0; axis < 3; axis++) {
        out->position[axis] = static_cast<float>(position[axis]);
        if (out->back_faces) {
            out->local_eye[axis] = eye[axis] - out->position[axis];
        }
    }
    return 1;
}

static void prepare_local_planes(TerrainMeshCull *cull) {
    for (unsigned view = 0; view < cull->frustums; view++) {
        float offset[3];
        for (unsigned axis = 0; axis < 3; axis++) {
            offset[axis] = cull->position[axis] - origins[view][axis];
        }
        for (unsigned plane = 0; plane < 5; plane++) {
            const float *source = planes[view][plane];
            float *destination = cull->planes[view][plane];
            for (unsigned axis = 0; axis < 3; axis++) {
                destination[axis] = source[axis];
            }
            destination[3] = source[0] * offset[0] + source[1] * offset[1] + source[2] * offset[2] + source[3];
            cull->fine_offsets[view][plane] =
                (destination[3] + normal_lengths[view][plane] * cull->margin) *
                static_cast<int>(TERRAIN_FINE_SCALE);
        }
    }
    cull->planes_ready = true;
}

template <bool Fine>
static unsigned classify(const TerrainMeshCull *cull, unsigned index, unsigned *plane_masks) {
    const TerrainMeshCluster *cluster = &cull->clusters[index];
    unsigned result = TERRAIN_CULL_OUTSIDE;
    for (unsigned view = 0; view < cull->frustums; view++) {
        unsigned mask = 0;
        unsigned plane;
        for (plane = 0; plane < 5; plane++) {
            const float *p = cull->planes[view][plane];
            unsigned corner = corners[view][plane];
            float x = corner & 1 ? cluster->high[0] + cull->margin : cluster->low[0] - cull->margin;
            float y = corner & 2 ? cluster->high[1] + cull->margin : cluster->low[1] - cull->margin;
            float z = corner & 4 ? cluster->high[2] + cull->margin : cluster->low[2] - cull->margin;
            if (p[0] * x + p[1] * y + p[2] * z + p[3] <= 0.0f) {
                mask = TERRAIN_CULL_VIEW_OUTSIDE;
                break;
            }
            if constexpr (Fine) {
                x = corner & 1 ? cluster->low[0] - cull->margin : cluster->high[0] + cull->margin;
                y = corner & 2 ? cluster->low[1] - cull->margin : cluster->high[1] + cull->margin;
                z = corner & 4 ? cluster->low[2] - cull->margin : cluster->high[2] + cull->margin;
                if (p[0] * x + p[1] * y + p[2] * z + p[3] <= 0.0f) {
                    mask |= 1u << plane;
                }
            }
        }
        plane_masks[view] = mask;
        if (plane == 5) {
            if (!mask) {
                return TERRAIN_CULL_INSIDE;
            }
            result = TERRAIN_CULL_INTERSECT;
        }
    }
    return result;
}

static unsigned classify_cluster(const TerrainMeshCull *cull, unsigned index, unsigned *plane_masks) {
    return cull->fine ? classify<true>(cull, index, plane_masks) : classify<false>(cull, index, plane_masks);
}

static int fine_visible(const TerrainMeshCull *cull, unsigned index, const unsigned *plane_masks) {
    const TerrainFineCluster *cluster = &cull->fine[index];
    if (cluster->low[0] > cluster->high[0]) {
        return 1;
    }
    for (unsigned view = 0; view < cull->frustums; view++) {
        unsigned mask = plane_masks[view];
        if (mask & TERRAIN_CULL_VIEW_OUTSIDE) {
            continue;
        }
        while (mask) {
            unsigned plane = static_cast<unsigned>(__builtin_ctz(mask));
            const float *p = cull->planes[view][plane];
            unsigned corner = corners[view][plane];
            float x = static_cast<float>(corner & 1 ? cluster->high[0] : cluster->low[0]);
            float y = static_cast<float>(corner & 2 ? cluster->high[1] : cluster->low[1]);
            float z = static_cast<float>(corner & 4 ? cluster->high[2] : cluster->low[2]);
            if (p[0] * x + p[1] * y + p[2] * z + cull->fine_offsets[view][plane] <= 0.0f) {
                break;
            }
            mask &= mask - 1;
        }
        if (!mask) {
            return 1;
        }
    }
    return 0;
}

unsigned terrain_mesh_culling_children(TerrainMeshCull *cull, unsigned parent) {
    TerrainClusterVisibility *cached = cull->visibility ? &cull->visibility[parent] : nullptr;
    unsigned valid = 1u << cull->margin_index;
    if (cached) {
        if (cached->revision != cull->revision || cached->era != cull->era) {
            cached->revision = cull->revision;
            cached->era = cull->era;
            cached->valid = 0;
        }
        if (cached->valid & valid) {
            return cached->children[cull->margin_index];
        }
    }
    if (!cull->planes_ready) {
        prepare_local_planes(cull);
    }
    unsigned plane_masks[2];
    unsigned state = classify_cluster(cull, parent, plane_masks);
    unsigned mask = 0;
    if (state == TERRAIN_CULL_INSIDE || (state != TERRAIN_CULL_OUTSIDE && !cull->fine)) {
        mask = (1u << TERRAIN_FINE_PER_CLUSTER) - 1;
    } else if (state == TERRAIN_CULL_INTERSECT) {
        unsigned first = parent * TERRAIN_FINE_PER_CLUSTER;
        unsigned count = cull->fine_count;
        unsigned end = count - first < TERRAIN_FINE_PER_CLUSTER ? count : first + TERRAIN_FINE_PER_CLUSTER;
        for (unsigned child = first; child < end; child++) {
            if (fine_visible(cull, child, plane_masks)) {
                mask |= 1u << (child - first);
            }
        }
    }
    if (cached) {
        cached->children[cull->margin_index] = static_cast<unsigned short>(mask);
        cached->valid |= valid;
    }
    return mask;
}

static int may_face_eye(const TerrainMeshCull *cull, unsigned facing, float low, float high) {
    unsigned axis = facing >> 1;
    float eye = cull->local_eye[axis];
    return facing & 1 ? eye + BACK_FACE_MARGIN > low : eye - BACK_FACE_MARGIN < high;
}

unsigned terrain_mesh_culling_front_faces(const TerrainMeshCull *cull, unsigned parent, unsigned children) {
    const TerrainMeshCluster *cluster = &cull->clusters[parent];
    unsigned facing = cluster->facing;
    if (!cull->back_faces || facing == TERRAIN_FACING_MIXED || !children) {
        return children;
    }
    unsigned axis = facing >> 1;
    if (!may_face_eye(cull, facing, cluster->low[axis], cluster->high[axis])) {
        return 0;
    }
    if (!cull->fine) {
        return children;
    }
    unsigned first = parent * TERRAIN_FINE_PER_CLUSTER;
    unsigned count = cull->fine_count;
    unsigned end = count - first < TERRAIN_FINE_PER_CLUSTER ? count : first + TERRAIN_FINE_PER_CLUSTER;
    for (unsigned child = first; child < end; child++) {
        unsigned bit = 1u << (child - first);
        const TerrainFineCluster *fine = &cull->fine[child];
        if (!(children & bit) || fine->low[0] > fine->high[0]) {
            continue;
        }
        /* Outward-rounded sixteenths only widen the tested range */
        float low = static_cast<float>(fine->low[axis]) * (1.0f / static_cast<int>(TERRAIN_FINE_SCALE));
        float high = static_cast<float>(fine->high[axis]) * (1.0f / static_cast<int>(TERRAIN_FINE_SCALE));
        if (!may_face_eye(cull, facing, low, high)) {
            children &= ~bit;
        }
    }
    return children;
}
