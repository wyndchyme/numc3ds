#include "ui/framework/ui_resource_views.h"
#include "game_views.h"
#include "ui_public_nine_patch.h"
#include "ui_runtime.h"
#include "ui_menu_theme.h"

using CreateLayer = void(__attribute__((pcs("aapcs-vfp"))) *)(void **, void *, const int *, int, int, float, float);
using DrawLayer = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, float, float);

void *ui_public_nine_patch_create(void *screen, const char *resource, int resource_type, NuMC3DS_UiRect source,
                                  int border_x, int border_y, int width, int height) {
    if (!screen || !resource || !ui_resources_ready() || source.x < 0 || source.y < 0 || source.width <= 0 ||
        source.height <= 0 || border_x < 0 || border_y < 0 || border_x > source.width / 2 ||
        border_y > source.height / 2 || width <= 0 || height <= 0 || border_x > width / 2 || border_y > height / 2) {
        return nullptr;
    }

    u32 location[5] = {};
    u32 texture[8] = {};
    u32 factory[8] = {};
    void *group = (static_cast<MinecraftGameView *>(ui_screen_game(screen)))->textures;
    resource_type = ui_menu_theme_type(resource, resource_type);
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(location, resource, resource_type);
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(texture, group, location, 0);
    void *native_texture = (reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref))(texture);
    void *image = native_texture ? (reinterpret_cast<void *(*)(void *)>(SEAM_Texture_getImageContainer))(native_texture)
                                 : nullptr;
    unsigned image_width = image ? (static_cast<UiImageContainerView *>(image))->width : 0;
    unsigned image_height = image ? (static_cast<UiImageContainerView *>(image))->height : 0;
    int valid = static_cast<unsigned>(source.x) <= image_width && static_cast<unsigned>(source.y) <= image_height &&
                static_cast<unsigned>(source.width) <= image_width - static_cast<unsigned>(source.x) &&
                static_cast<unsigned>(source.height) <= image_height - static_cast<unsigned>(source.y);
    void *layer = nullptr;
    if (valid) {
        int rectangle[4] = {source.x, source.y, source.width, source.height};
        (reinterpret_cast<void (*)(void *, void *, const void *)>(SEAM_NinePatchFactory_ctor))(factory, group,
                                                                                               location);
        (reinterpret_cast<CreateLayer>(SEAM_NinePatchFactory_createSymmetrical))(
            &layer, factory, rectangle, border_x, border_y, static_cast<float>(width), static_cast<float>(height));
    }
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
    return layer;
}

void ui_public_nine_patch_draw(void *layer, NuMC3DS_UiRect bounds) {
    if (!layer || bounds.width <= 0 || bounds.height <= 0) {
        return;
    }
    (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(layer, static_cast<float>(bounds.width),
                                                                        static_cast<float>(bounds.height));
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<void *>(SEAM_UiWhiteColor));
    (reinterpret_cast<DrawLayer>(SEAM_NinePatchLayer_draw))(layer, reinterpret_cast<void *>(SEAM_UiTessellator),
                                                            static_cast<float>(bounds.x), static_cast<float>(bounds.y));
}
