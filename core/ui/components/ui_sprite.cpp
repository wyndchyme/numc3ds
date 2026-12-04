#include "ui/framework/ui_resource_views.h"
#include "game_views.h"
#include "ui_sprite.h"
#include "ui_menu_theme.h"

void *ui_sprite_create(void *screen, const char *resource, int x, int y, int width, int height, int source_x,
                       int source_y, int source_width, int source_height) {
    return ui_sprite_create_from_location(screen, resource, 0, x, y, width, height, source_x, source_y, source_width,
                                          source_height);
}

void *ui_sprite_create_from_location(void *screen, const char *resource, int resource_type, int x, int y, int width,
                                     int height, int source_x, int source_y, int source_width, int source_height) {
    u32 location[5];
    u32 texture[8] = {};

    if (!ui_resources_ready() || !screen || !resource) {
        return nullptr;
    }
    resource_type = ui_menu_theme_type(resource, resource_type);
    zero(location, sizeof(location));
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(location, resource, resource_type);
    /* sprite construction needs GPU dimensions, so upload the texture first */
    void *group = (static_cast<MinecraftGameView *>(ui_screen_game(screen)))->textures;
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(texture, group, location, 0);
    void *image = (reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref))(texture);
    int ready = image && (reinterpret_cast<int (*)(const void *)>(SEAM_TextureBase_isCreated))(image);
    if (!ready) {
        (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
        return nullptr;
    }
    void *memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        0xA8, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
        return nullptr;
    }
    void *sprite = (reinterpret_cast<SpriteCtorFn>(SEAM_Sprite_ctor))(
        memory, ui_screen_game(screen), x, y, width, height, location, source_x, source_y, source_width, source_height);
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
    if (!sprite) {
        (reinterpret_cast<void (*)(void *)>(SEAM_operator_delete))(memory);
        return nullptr;
    }
    return sprite;
}

void ui_sprite_draw(void *sprite) {
    if (sprite) {
        (reinterpret_cast<void (*)(void *)>(SEAM_Sprite_render))(sprite);
    }
}

void ui_sprite_destroy(void *sprite) {
    if (!sprite) {
        return;
    }
    (reinterpret_cast<MeshDtorFn>(SEAM_Mesh_dtor))(static_cast<u8 *>((static_cast<UiSpriteView *>(sprite))->mesh));
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(
        static_cast<u8 *>((static_cast<UiSpriteView *>(sprite))->texture));
    (reinterpret_cast<void (*)(void *)>(SEAM_MaterialPtr_dtor))(
        static_cast<u8 *>((static_cast<UiSpriteView *>(sprite))->material));
    (reinterpret_cast<void (*)(void *)>(SEAM_operator_delete))(sprite);
}
