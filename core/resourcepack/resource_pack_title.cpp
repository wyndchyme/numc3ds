#include "resource_pack_title.h"
#include "game_views.h"
#include "ui/framework/ui_resource_views.h"
#include "ui_seam_bridge.h"
#include "ui_sprite.h"

#include <cstddef>

struct CubemapTitleView {
    u8 reserved00[0x118];
    const char *language;
    UiSpriteView *title;
};

static_assert(offsetof(CubemapTitleView, title) == 0x11C);

static constexpr char title_path[] = "textures/gui/title3DS";
static constexpr char japanese_title_path[] = "textures/gui/title3DS_jp";

void resource_pack_title_invalidate(void *game) {
    void *group = static_cast<MinecraftGameView *>(game)->textures;
    if (!group) {
        return;
    }
    // the native textures.list omits both title logos, drop their cached image data before the next draw
    static constexpr const char *paths[] = {title_path, japanese_title_path};
    for (const char *path : paths) {
        u32 location[5]{};
        reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor)(location, path, 0);
        void *entry = reinterpret_cast<void *(*)(void *, const u32 *)>(SEAM_TextureGroup_getTexture)(group, location);
        if (entry) {
            reinterpret_cast<void (*)(void *)>(SEAM_ManagedTexture3DS_softUnload)(entry);
        }
    }
}

int resource_pack_title_refresh(void *screen) {
    auto *view = static_cast<CubemapTitleView *>(screen);
    if (!view->title) {
        return 1;
    }
    const char *path = view->language && streq(view->language, "ja") ? japanese_title_path : title_path;
    // the native title uses a 256x102 crop at (0, 13), with UVs normalized to the current texture size
    auto *title = static_cast<UiSpriteView *>(ui_sprite_create(screen, path, 72, 39, 256, 102, 0, 13, 0, 0));
    if (!title) {
        return 0;
    }
    ui_sprite_destroy(view->title);
    view->title = title;
    return 1;
}
