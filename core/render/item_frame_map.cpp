#include "world/world_views.h"
#include "../seams.h"
#include "item_frame_map.h"
#include "map/map_renderer.h"
#include "map/map_transform.h"
#include "../item/map_item.h"
#include "../state.h"

using DrawItemFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, void *, float);
using DrawFrameFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, void *, int, float);
constinit static NuMC3DS_Hook item_hook{};
constinit static NuMC3DS_Hook frame_hook{};

static int has_map(void *frame) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_ItemInstance_getId))(
               static_cast<u8 *>((static_cast<ItemFrameEntityView *>(frame))->item)) == 358;
}

[[gnu::pcs("aapcs-vfp")]] static void on_draw_frame(void *renderer, void *source, void *frame, int map_frame,
                                                            float partial) {
    reinterpret_cast<DrawFrameFn>(frame_hook.trampoline)(renderer, source, frame, map_frame || has_map(frame), partial);
}

[[gnu::pcs("aapcs-vfp")]] static void on_draw_item(void *renderer, void *source, void *frame, float partial) {
    MapTransform transform;
    if (!has_map(frame)) {
        reinterpret_cast<DrawItemFn>(item_hook.trampoline)(renderer, source, frame, partial);
        return;
    }
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_BlockSource_getLevel)(source);
    void *data = map_savedata_for(level, static_cast<u8 *>((static_cast<ItemFrameEntityView *>(frame))->item));
    if (!data) {
        reinterpret_cast<DrawItemFn>(item_hook.trampoline)(renderer, source, frame, partial);
        return;
    }
    void *map_renderer = map_renderer_get();
    if (!map_renderer) {
        reinterpret_cast<DrawItemFn>(item_hook.trampoline)(renderer, source, frame, partial);
        return;
    }
    unsigned int rotation;
    rotation = static_cast<ItemFrameEntityView *>(frame)->rotation;
    map_transform_push(&transform);
    map_transform_rotate(&transform, static_cast<float>(rotation % 4) * -90.0f, 0, 0, 1);
    map_transform_translate(&transform, 0, 0, 0.5625f);
    map_transform_rotate(&transform, 180.0f, 0, 0, 1);
    map_transform_rotate(&transform, 180.0f, 0, 1, 0);
    map_transform_scale(&transform, 0.0078125f);
    map_transform_translate(&transform, -64, -64, 0);
    map_renderer_render(map_renderer, static_cast<ItemFrameEntityView *>(frame)->position, source, data, partial, 1,
                        !is_locator_map(static_cast<u8 *>((static_cast<ItemFrameEntityView *>(frame))->item)));
    map_transform_pop(&transform);
}

int item_frame_map_install() {
    zero(&item_hook, sizeof(item_hook));
    item_hook.target = SEAM_ItemFrameRenderer_drawItem;
    item_hook.expected[0] = 0xE92D4FF7u;
    item_hook.expected[1] = 0xE1A09001u;
    item_hook.replacement = reinterpret_cast<u32>(on_draw_item);
    int result = s->host.install_hook(&item_hook);
    if (result) {
        return result;
    }
    zero(&frame_hook, sizeof(frame_hook));
    frame_hook.target = SEAM_ItemFrameRenderer_drawFrame;
    frame_hook.expected[0] = 0xE92D40F0u;
    frame_hook.expected[1] = 0xE1A04000u;
    frame_hook.replacement = reinterpret_cast<u32>(on_draw_frame);
    result = s->host.install_hook(&frame_hook);
    if (result) {
        return result;
    }
    return map_renderer_install();
}
