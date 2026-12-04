#include "item/map_saved_data_view.h"
#include "../../seams.h"
#include "map_renderer.h"

enum {
    MAP_RENDERER_INSTANCE_REGISTRY = 0xAC,
    MAP_INSTANCE_NODE_KEY = 0x10,
    MAP_INSTANCE_NODE_RIGHT = 0xC,
    MAP_INSTANCE_NODE_VALUE = 0x14,
};

void *map_renderer_get() {
    void *dispatcher = reinterpret_cast<void *(*)()>(SEAM_ServiceLocator_getInstance)();
    return dispatcher ? reinterpret_cast<void *(*)(void *, unsigned)>(SEAM_ServiceLocator_getService)(dispatcher, 0x3b)
                      : nullptr;
}

MapInstance *map_renderer_get_instance(void *renderer, void *data) {
    MapInstance **slot = reinterpret_cast<MapInstance **(*)(void *, void *)>(SEAM_StringKeyedRegistry_getOrInsert)(
        static_cast<u8 *>(renderer) + MAP_RENDERER_INSTANCE_REGISTRY,
        reinterpret_cast<u8 *>(&static_cast<MapSavedDataView *>(data)->id));
    if (!*slot) {
        *slot = map_instance_create(renderer, data);
    }
    return *slot;
}

static MapInstance *map_renderer_find_instance(void *renderer, void *data) {
    if (!renderer || !data) {
        return nullptr;
    }
    u8 *registry = static_cast<u8 *>(renderer) + MAP_RENDERER_INSTANCE_REGISTRY;
    u8 *header = *reinterpret_cast<u8 **>(registry + MAP_INSTANCE_NODE_KEY);
    if (!header) {
        return nullptr;
    }
    u8 *node = *reinterpret_cast<u8 **>(header + 4);
    u8 *candidate = header;
    void *key = reinterpret_cast<u8 *>(&static_cast<MapSavedDataView *>(data)->id);
    while (node) {
        int compare =
            reinterpret_cast<int (*)(void *, void *)>(SEAM_gstd_string_compare)(node + MAP_INSTANCE_NODE_KEY, key);
        if (compare < 0) {
            node = *reinterpret_cast<u8 **>(node + MAP_INSTANCE_NODE_RIGHT);
        } else {
            candidate = node;
            node = *reinterpret_cast<u8 **>(node + 8);
        }
    }
    if (candidate == header) {
        return nullptr;
    }
    if (reinterpret_cast<int (*)(void *, void *)>(SEAM_gstd_string_compare)(key, candidate + MAP_INSTANCE_NODE_KEY) <
        0) {
        return nullptr;
    }
    return *reinterpret_cast<MapInstance **>(candidate + MAP_INSTANCE_NODE_VALUE);
}

void map_renderer_update(void *data) {
    void *renderer = map_renderer_get();
    if (!renderer || !data || !static_cast<MapSavedDataView *>(data)->pixels) {
        return;
    }
    MapInstance *instance = map_renderer_find_instance(renderer, data);
    if (instance) {
        instance->dirty = 1;
    }
}
