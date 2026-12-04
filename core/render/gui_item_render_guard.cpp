#include "gui_item_render_guard.h"

#include "../hook_manager.h"
#include "../state.h"
#include "../seams.h"

enum {
    ITEM_INSTANCE_ITEM = 12,
};

constinit static NuMC3DS_Hook render_gui_item_hook{};
constinit static NuMC3DS_Hook render_gui_item_new_hook{};

[[gnu::pcs("aapcs-vfp")]] static void on_render_gui_item_new(void *renderer, const void *item, int context,
                                                                     int glint, float x, float y, float alpha,
                                                                     float brightness, float scale) {
    if (!item || *static_cast<const signed char *>(item) <= 0 ||
        !*reinterpret_cast<void *const *>(static_cast<const u8 *>(item) + ITEM_INSTANCE_ITEM)) {
        return;
    }

    /* visible x bounds in the native 16 texel item canvas: paper/filled map [0,15), empty map [1,16)
       each is half a texel off center. apply the shift at GUI scale before hotbar or inventory submits the quad */
    int id = reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_getId)(item);
    if (id == 339 || id == 358) {
        x += 0.5f * scale;
    } else if (id == 395) {
        x -= 0.5f * scale;
    }

    using Render =
        void(__attribute__((pcs("aapcs-vfp"))) *)(void *, const void *, int, int, float, float, float, float, float);
    reinterpret_cast<Render>(render_gui_item_new_hook.trampoline)(renderer, item, context, glint, x, y, alpha,
                                                                  brightness, scale);
}

static void on_render_gui_item(void *this_ptr, void *font, const void *item, int x, int y, float alpha, float scale) {
    if (!item) {
        return;
    }
    /* ItemInstance: mCount is at offset 0, mItem pointer is at offset 12 (0xC) */
    if (*static_cast<const signed char *>(item) <= 0) {
        return;
    }
    if (*reinterpret_cast<void *const *>(static_cast<const char *>(item) + ITEM_INSTANCE_ITEM) == nullptr) {
        return;
    }

    using fn_t = void (*)(void *, void *, const void *, int, int, float, float);
    reinterpret_cast<fn_t>(render_gui_item_hook.trampoline)(this_ptr, font, item, x, y, alpha, scale);
}

int gui_item_render_guard_install_hook() {
    render_gui_item_hook.target = SEAM_ItemRenderer_renderGuiItem;
    render_gui_item_hook.replacement = reinterpret_cast<u32>(on_render_gui_item);
    render_gui_item_hook.expected[0] = 0xE92D41F0u;
    render_gui_item_hook.expected[1] = 0xE1A05003u;
    int result = s->host.install_hook(&render_gui_item_hook);
    if (result) {
        return result;
    }
    render_gui_item_new_hook.target = SEAM_ItemRenderer_renderGuiItemNew;
    render_gui_item_new_hook.replacement = reinterpret_cast<u32>(on_render_gui_item_new);
    render_gui_item_new_hook.expected[0] = 0xE92D43F0u;
    render_gui_item_new_hook.expected[1] = 0xE1A06003u;
    return s->host.install_hook(&render_gui_item_new_hook);
}
