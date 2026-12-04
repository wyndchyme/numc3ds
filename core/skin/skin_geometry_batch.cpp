#include "skin_geometry_batch.h"
#include "../../seams.h"

using GeometryGroupBeginBatchFn = void (*)(void *geometry_group, u32 capacity);
using GeometryGroupBuildPendingFn = void (*)(void *geometry_group);
using ResourceLocationCtorFn = void (*)(void *out, const char *path, int loader_id);
using SkinRepoLoadJsonFn = void (*)(void *geometry_group, const void *res_loc);

enum { RESOURCE_LOCATION_BYTES = 0x14, RESOURCE_LOADER_PACKAGE = 1 };

constinit static void *s_geometry_group{};
constinit static u32 s_free_slots{};

void skin_geometry_batch_begin(void *geometry_group, u32 capacity) {
    if (!geometry_group || !capacity) {
        return;
    }
    skin_geometry_batch_finish();
    reinterpret_cast<GeometryGroupBeginBatchFn>(SEAM_GeometryGroup_beginBatch)(geometry_group, capacity);
    s_geometry_group = geometry_group;
    s_free_slots = capacity;
}

int skin_geometry_batch_load(const char *json_path) {
    u32 res_loc[RESOURCE_LOCATION_BYTES / sizeof(u32)] = {};
    if (!json_path || !s_geometry_group || !s_free_slots) {
        return 0;
    }
    s_free_slots--;
    reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor)(res_loc, json_path, RESOURCE_LOADER_PACKAGE);
    reinterpret_cast<SkinRepoLoadJsonFn>(SEAM_SkinRepository_loadJsonResource)(s_geometry_group, res_loc);
    return 1;
}

void skin_geometry_batch_finish() {
    if (!s_geometry_group) {
        return;
    }
    reinterpret_cast<GeometryGroupBuildPendingFn>(SEAM_GeometryGroup_buildPending)(s_geometry_group);
    s_geometry_group = nullptr;
    s_free_slots = 0;
}
