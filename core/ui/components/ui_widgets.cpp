#include "ui_heap.h"
#include "../../../diagnostics/messages.h"
#include "ui_widgets.h"

#include "game_types.h"
#include "seams.h"
#include "ui_seam_bridge.h"
#include "ui_text_style.h"
#include "ui_grid_button_input.h"
#include "ui_menu_theme.h"

enum {
    TEXTURE_IMAGE_WIDTH = 0x14,
    TEXTURE_IMAGE_HEIGHT = 0x18,
    WORLD_SWITCH_TRACK_ENABLED = 0x40,
    WORLD_SWITCH_TRACK_GEOMETRY = 0x20,
};

enum {
    BUTTON_VTBL_RENDER = 7,
};

enum {
    GUI_BUTTON_ALLOC_SIZE = 0xA4,
    WORLD_SWITCH_ALLOC_SIZE = 0x148,
    GUI_TEXT_ALLOC_SIZE = 0xC0,
    WARNING_SCREEN_LABEL_OFFSET = 0xA4, /* offset to gstd::string message in WarningScreen */
    SHARED_COUNT_FLAG_OFFSET = 0x08,    /* offset to valid/active flag in std::__shared_count */
};

void ui_button_set_label(void *button, const char *text) {
    if (!button) {
        return;
    }

    UiButtonView *btn = static_cast<UiButtonView *>(button);
    ui_seam_string_set(&btn->label, text);

    void *game = btn->game;
    void *font = game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + GAME_SMALL_FONT_OFFSET) : nullptr;
    if (font) {
        btn->cached_label_width = ui_seam_text_width(font, &btn->label, 1.0f);
    }
}

void ui_button_set_text_color(void *button, const Color *color) {
    UiButtonView *btn = static_cast<UiButtonView *>(button);
    if (!btn || !color) {
        return;
    }
    btn->normal_label = *color;
    btn->pressed_label = *color;
}

static void button_texture_size(void *texture_handle, float *width, float *height) {
    void *texture = (reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref))(texture_handle);
    *width = 0.0f;
    *height = 0.0f;
    if (!texture) {
        return;
    }
    /* NinePatchFactory_ctor needs image dimensions from the lazy-loading native accessor */
    void *image = (reinterpret_cast<void *(*)(void *)>(SEAM_Texture_getImageContainer))(texture);
    if (image) {
        *width = static_cast<float>(*reinterpret_cast<u32 *>(static_cast<u8 *>(image) + TEXTURE_IMAGE_WIDTH));
        *height = static_cast<float>(*reinterpret_cast<u32 *>(static_cast<u8 *>(image) + TEXTURE_IMAGE_HEIGHT));
    }
}

void ui_button_set_background_resource(void *button, const char *resource, int resource_type) {
    UiButtonView *view = static_cast<UiButtonView *>(button);
    UiNinePatchLayerView *layers[3];
    u32 location[5];
    u32 texture[8];

    if (!view || !view->game || !resource) {
        return;
    }
    resource_type = ui_menu_theme_type(resource, resource_type);
    void *texture_group = *reinterpret_cast<void **>(static_cast<u8 *>(view->game) + GAME_SMALL_FONT_OFFSET - 4);
    if (!texture_group) {
        return;
    }
    layers[0] = static_cast<UiNinePatchLayerView *>(view->normal_background);
    layers[1] = static_cast<UiNinePatchLayerView *>(view->pressed_background);
    layers[2] = static_cast<UiNinePatchLayerView *>(view->inactive_background);
    zero(location, sizeof(location));
    zero(texture, sizeof(texture));
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(location, resource, resource_type);
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(texture, texture_group, location, 0);
    float new_width;
    float new_height;
    button_texture_size(texture, &new_width, &new_height);
    for (unsigned index = 0; index < 3; index++) {
        if (layers[index]) {
            float old_width;
            float old_height;
            button_texture_size(layers[index]->texture, &old_width, &old_height);
            if (old_width > 0.0f && old_height > 0.0f && new_width > 0.0f && new_height > 0.0f) {
                float horizontal_scale = old_width / new_width;
                float vertical_scale = old_height / new_height;
                /* native construction normalized UVs against the active pack
                   keep source pixel coordinates when pinning a different-size sheet */
                for (unsigned int quad_index = 0; quad_index < 9; quad_index++) {
                    UiNinePatchQuad *quad = &layers[index]->quads[quad_index];
                    quad->u1 *= horizontal_scale;
                    quad->u2 *= horizontal_scale;
                    quad->v1 *= vertical_scale;
                    quad->v2 *= vertical_scale;
                }
            }
            /* assign() keeps a cached texture when the group is unchanged
               Reconstruct the handle so it resolves the new resource path */
            (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(layers[index]->texture);
            (reinterpret_cast<TexturePtrCopyCtor>(SEAM_TexturePtrCopyCtor))(layers[index]->texture, texture);
        }
    }
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
}

void ui_button_set_latched(void *button, int latched) {
    if (button) {
        (static_cast<UiButtonView *>(button))->visual_press_on_drag = static_cast<u8>(latched != 0);
    }
}

void ui_button_set_manual_render(void *button, int manual) {
    if (button) {
        (static_cast<UiButtonView *>(button))->hidden_from_screen_pass = static_cast<u8>(manual != 0);
    }
}

void ui_play_button_sound(void *screen) {
    void *game = ui_screen_game(screen);
    ui_seam_play_click_sound(game);
}

const char *ui_button_label(void *button) {
    const char *label = nullptr;
    if (button) {
        cp(&label, &(static_cast<UiButtonView *>(button))->label, sizeof(label));
    }
    return label ? label : "";
}

static void prepare_button_background(UiButtonView *button_view) {
    float width = static_cast<float>(button_view->element.width);
    float height = static_cast<float>(button_view->element.height);

    ui_seam_nine_patch_set_size(button_view->normal_background, width, height);
    ui_seam_nine_patch_set_size(button_view->pressed_background, width, height);
    ui_seam_nine_patch_set_size(button_view->inactive_background, width, height);
}

int ui_create_button_shared(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                            int screen_mask, UiShared *out) {
    if (!screen || !out) {
        return 0;
    }
    zero(out, sizeof(*out));
    void *memory = ui_seam_heap_alloc(GUI_BUTTON_ALLOC_SIZE);
    if (!memory) {
        return 0;
    }

    void *object = ui_seam_gui_button_ctor(memory, ui_screen_game(screen), id, x, y, width, height, label);
    if (!object) {
        ui_heap_free(memory);
        return 0;
    }

    ui_seam_gui_button_build_background(object);
    prepare_button_background(static_cast<UiButtonView *>(object));

    if (!ui_shared_from_object(object, out)) {
        return 0;
    }

    /* the caller attaches the returned shared reference to its screen or container */
    UiButtonView *button_view = static_cast<UiButtonView *>(object);
    button_view->owner = ui_screen_button_owner(screen);
    ui_element_set_visible(button_view, visible);
    ui_element_set_screen(button_view, screen_mask);

    return 1;
}

void *ui_create_button(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                       int screen_mask) {
    UiShared shared = {};
    if (!ui_create_button_shared(screen, id, x, y, width, height, label, visible, screen_mask, &shared)) {
        return nullptr;
    }
    void *object = shared.object;
    ui_screen_add_button(screen, &shared);
    ui_shared_release(&shared);
    return object;
}

void *ui_create_grid_button(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                            int screen_mask) {
    return ui_create_grid_button_extended(screen, id, x, y, width, height, label, visible, screen_mask,
                                          GUI_BUTTON_ALLOC_SIZE);
}

void *ui_create_grid_button_extended(void *screen, int id, int x, int y, int width, int height, const char *label,
                                     int visible, int screen_mask, unsigned size) {
    if (size < GUI_BUTTON_ALLOC_SIZE) {
        return nullptr;
    }
    void *memory = ui_seam_heap_alloc(size);
    if (!memory) {
        return nullptr;
    }

    void *object = ui_seam_gui_button_ctor(memory, ui_screen_game(screen), id, x, y, width, height, label);
    if (!object) {
        ui_heap_free(memory);
        return nullptr;
    }

    if (!ui_grid_button_enable_input(object)) {
        release_obj(object);
        return nullptr;
    }

    ui_seam_gui_button_build_background(object);
    prepare_button_background(static_cast<UiButtonView *>(object));

    UiButtonView *button_view = static_cast<UiButtonView *>(object);
    button_view->owner = ui_screen_button_owner(screen);
    ui_element_set_visible(button_view, visible);
    ui_element_set_screen(button_view, screen_mask);

    return object;
}

void *ui_create_hud_button(void *screen, int id, int x, int y, int width, int height, int visible, int chat_icon) {
    UiShared shared = {nullptr, nullptr};
    u8 type = static_cast<u8>(id);
    u32 icon_resource[5];
    u32 background_resource[5];

    Rect icon_normal = {0x40, 0x70, 0x10, 0x10};
    Rect icon_pressed = {0x40, 0x70, 0x10, 0x10};
    Rect background_normal = {0x48, 0xB8, 0x0E, 0x0E};
    Rect background_hover = {0x56, 0xB8, 0x0E, 0x0E};
    Rect background_pressed = {0x56, 0xB8, 0x0E, 0x0E};

    zero(icon_resource, sizeof(icon_resource));
    zero(background_resource, sizeof(background_resource));

    (reinterpret_cast<HudButtonFactory>(SEAM_HudButtonFactory))(reinterpret_cast<Shared *>(&shared),
                                                                ui_screen_game(screen), &type, &x, &y, &width, &height);
    if (!shared.object || !shared.control) {
        return nullptr;
    }

    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(background_resource,
                                                                         "textures/gui/spritesheet", 0);
    if (chat_icon) {
        icon_normal.x = icon_pressed.x = 0x60;
        icon_normal.y = icon_pressed.y = 0xE0;
    }
    /* theme the chat button background and load the mod's chat icon from its packaged vanilla sheet */
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(
        icon_resource,
        chat_icon ? "resourcepacks/vanilla/client/textures/gui/spritesheet.png" : "textures/gui/spritesheet",
        chat_icon ? 1 : 0);

    (reinterpret_cast<HudButtonSkin>(SEAM_HudButtonSkin))(shared.object, icon_resource, background_resource,
                                                          &icon_normal, &icon_pressed, &background_normal,
                                                          &background_hover, &background_pressed, 4, 4, 1, 4);

    if (chat_icon) {
        *reinterpret_cast<int *>(static_cast<u8 *>(shared.object) + SEAM_HudButtonSkin_iconOffsetX) += 2;
        *reinterpret_cast<int *>(static_cast<u8 *>(shared.object) + SEAM_HudButtonSkin_iconOffsetY) -= 2;
    } else {
        *reinterpret_cast<int *>(static_cast<u8 *>(shared.object) + SEAM_HudButtonSkin_iconOffsetX) -= 1;
    }

    void *object = shared.object;
    ui_element_set_visible(object, visible);
    ui_element_set_screen(object, UI_SCREEN_BOTTOM);
    ui_screen_add_button(screen, &shared);
    ui_shared_release(&shared);

    return object;
}

void ui_button_draw_native(void *screen, void *button, int touch_x, int touch_y) {
    UiButtonView *btn = static_cast<UiButtonView *>(button);
    if (!btn || !btn->element.visible) {
        return;
    }
    void **vtable = *reinterpret_cast<void ***>(btn);
    (reinterpret_cast<void (*)(void *, void *, int, int)>(vtable[BUTTON_VTBL_RENDER]))(btn, ui_screen_game(screen),
                                                                                       touch_x, touch_y);
}

static void emit_quad(void *tess, const UiNinePatchQuad *quad, float x, float y) {
    TessellatorVertexUvFn vertex = reinterpret_cast<TessellatorVertexUvFn>(SEAM_Tessellator_vertexUVFloats);
    vertex(tess, x + quad->x1, y + quad->y2, quad->z, quad->u1, quad->v2);
    vertex(tess, x + quad->x2, y + quad->y2, quad->z, quad->u2, quad->v2);
    vertex(tess, x + quad->x2, y + quad->y1, quad->z, quad->u2, quad->v1);
    vertex(tess, x + quad->x1, y + quad->y1, quad->z, quad->u1, quad->v1);
}

void ui_mesh_cache_reset(UiMeshCache *cache) {
    if (!cache) {
        return;
    }
    if (cache->ready) {
        (reinterpret_cast<MeshDtorFn>(SEAM_Mesh_dtor))(cache->words);
    }
    zero(cache, sizeof(*cache));
}

void *ui_buttons_draw_native_cached(UiMeshCache *cache, void **buttons, unsigned count, void *pressed) {
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);

    if (!cache) {
        return nullptr;
    }

    if (!cache->ready) {
        (reinterpret_cast<TessellatorBeginFn>(SEAM_Tessellator_beginMaxVertices))(tess, count * 36u);

        for (unsigned i = 0; i < count; i++) {
            UiButtonView *btn = static_cast<UiButtonView *>(buttons[i]);
            if (!btn || !btn->element.visible) {
                continue;
            }

            UiNinePatchLayerView *layer = static_cast<UiNinePatchLayerView *>(
                btn->element.active ? btn->normal_background : btn->inactive_background);
            if (!layer) {
                continue;
            }

            if (!cache->texture) {
                cache->texture = layer->texture;
            }

            for (unsigned j = 0; j < 9; j++) {
                if (!(layer->hidden_quads & (1u << j))) {
                    emit_quad(tess, &layer->quads[j], static_cast<float>(btn->element.x),
                              static_cast<float>(btn->element.y));
                }
            }
        }

        (reinterpret_cast<TessellatorEndFn>(SEAM_Tessellator_end))(cache->words, tess, nullptr, 0);
        cache->ready = 1;
    }

    if (cache->texture) {
        (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
            reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
        (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(
            cache->words, reinterpret_cast<void *>(SEAM_UiNinePatchMaterial), cache->texture, 0, 0);
    }

    return pressed;
}

void ui_button_draw_background_cached(UiMeshCache *cache, void *button, int pressed) {
    UiButtonView *btn = static_cast<UiButtonView *>(button);
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);

    if (!cache || !btn || !btn->element.visible) {
        return;
    }

    if (!cache->ready) {
        UiNinePatchLayerView *layer = static_cast<UiNinePatchLayerView *>(
            btn->element.active ? (pressed ? btn->pressed_background : btn->normal_background)
                                : btn->inactive_background);
        if (!layer) {
            return;
        }

        cache->texture = layer->texture;
        (reinterpret_cast<TessellatorBeginFn>(SEAM_Tessellator_beginMaxVertices))(tess, 36u);

        for (unsigned j = 0; j < 9; j++) {
            if (!(layer->hidden_quads & (1u << j))) {
                emit_quad(tess, &layer->quads[j], static_cast<float>(btn->element.x),
                          static_cast<float>(btn->element.y));
            }
        }

        (reinterpret_cast<TessellatorEndFn>(SEAM_Tessellator_end))(cache->words, tess, nullptr, 0);
        cache->ready = 1;
    }

    if (cache->texture) {
        (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
            reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
        (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(
            cache->words, reinterpret_cast<void *>(SEAM_UiNinePatchMaterial), cache->texture, 0, 0);
    }
}

void ui_fill(void *screen, int x1, int y1, int x2, int y2, const Color *color) {
    ui_seam_fill_rect(screen, x1, y1, x2, y2, color);
}

void ui_button_draw_highlight(void *screen, void *button) {
    static constexpr Color yellow = {1.0f, 1.0f, 0.0f, 1.0f};
    UiElementView *elem = static_cast<UiElementView *>(button);
    if (!screen || !elem) {
        return;
    }

    ui_fill(screen, elem->x, elem->y, elem->x + elem->width, elem->y + 1, &yellow);
    ui_fill(screen, elem->x, elem->y + elem->height - 1, elem->x + elem->width, elem->y + elem->height, &yellow);
    ui_fill(screen, elem->x, elem->y, elem->x + 1, elem->y + elem->height, &yellow);
    ui_fill(screen, elem->x + elem->width - 1, elem->y, elem->x + elem->width, elem->y + elem->height, &yellow);
}

void ui_cached_text_set(void *screen, UiCachedText *cache, const char *text) {
    ui_cached_text_set_font(ui_screen_font(screen), cache, text);
}

void ui_cached_text_set_font(void *font, UiCachedText *cache, const char *text) {
    if (!cache) {
        return;
    }
    if (!text) {
        text = "";
    }

    unsigned i = 0;
    while (i < 151 && cache->text[i] && cache->text[i] == text[i]) {
        i++;
    }
    int same = (i < 151 && cache->text[i] == text[i]);
    if (same && cache->font == font) {
        return;
    }

    if (!cache->ready) {
        ui_seam_string_init(&cache->handle, text);
        cache->ready = 1;
    } else if (!same) {
        ui_seam_string_set(&cache->handle, text);
    }

    if (!same) {
        copy_text(cache->text, text, 151);
    }

    cache->font = font;
    cache->width = font ? ui_seam_text_width(font, &cache->handle, 1.0f) : 0;
}

void ui_cached_text_draw(void *screen, UiCachedText *cache, float x, float y, float shadow_offset, const Color *color) {
    void *font = ui_screen_font(screen);
    if (font && cache && cache->ready && cache->text[0]) {
        ui_seam_draw_text(font, x, y, shadow_offset, &cache->handle, color);
    }
}

int ui_cached_text_width_scaled(void *screen, UiCachedText *cache, float scale) {
    void *font = ui_screen_font(screen);
    if (!font || !cache || !cache->ready || !cache->text[0]) {
        return 0;
    }
    return ui_seam_text_width(font, &cache->handle, scale);
}

void ui_cached_text_reset(UiCachedText *cache) {
    if (!cache) {
        return;
    }
    if (cache->ready) {
        ui_seam_string_destroy(&cache->handle);
    }
    zero(cache, sizeof(*cache));
}

int ui_text_width(void *screen, const char *text) {
    UiCachedText temp;
    zero(&temp, sizeof(temp));
    ui_cached_text_set(screen, &temp, text);
    int width = temp.width;
    if (temp.ready) {
        ui_seam_string_destroy(&temp.handle);
    }
    return width;
}

int ui_shared_from_object(void *object, UiShared *shared) {
    if (!shared) {
        return 0;
    }
    shared->object = nullptr;
    shared->control = nullptr;
    if (!object) {
        return 0;
    }

    void *control = ui_seam_control_alloc();
    if (!control) {
        release_obj(object);
        return 0;
    }

    ui_seam_control_lock(control);
    if (*(static_cast<u8 *>(control) + SHARED_COUNT_FLAG_OFFSET)) {
        shared->object = object;
        shared->control = control;
        ui_seam_control_reference(control);
    }
    ui_seam_control_unlock(control);

    if (!shared->control) {
        release_obj(object);
        return 0;
    }
    return 1;
}

int ui_create_world_switch_shared(void *screen, int enabled, int id, UiShared *shared) {
    if (!shared) {
        return 0;
    }
    shared->object = nullptr;
    shared->control = nullptr;

    void *game = ui_screen_game(screen);
    void *memory = ui_seam_heap_alloc(WORLD_SWITCH_ALLOC_SIZE);
    if (!memory) {
        return 0;
    }

    u32 path[13];
    u32 track[18];
    u32 temp[18];
    zero(path, sizeof(path));
    zero(track, sizeof(track));
    zero(temp, sizeof(temp));

    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(
        path, *reinterpret_cast<void **>(static_cast<u8 *>(game) + GAME_SMALL_FONT_OFFSET - 4),
        reinterpret_cast<void *>(SEAM_WorldSwitch_trackResource), 0);
    (reinterpret_cast<TexturePtrCopyCtor>(SEAM_TexturePtrCopyCtor))(track, path);
    track[8] = 0;
    track[9] = 0;
    track[10] = 0x42040000u;
    track[11] = 0x41900000u;
    track[12] = 0;
    track[13] = 0xC3u;
    track[14] = 0x21u;
    track[15] = 0x12u;
    *(reinterpret_cast<u8 *>(track) + WORLD_SWITCH_TRACK_ENABLED) = 1;
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(path);

    (reinterpret_cast<TexturePtrCtor>(SEAM_TexturePtrCtor))(temp);
    temp[12] = 0;
    temp[13] = 0;
    temp[14] = 1;
    temp[15] = 1;
    (reinterpret_cast<TexturePtrAssign>(SEAM_TexturePtrAssign))(temp, track);
    cp(reinterpret_cast<u8 *>(temp) + WORLD_SWITCH_TRACK_GEOMETRY,
       reinterpret_cast<u8 *>(track) + WORLD_SWITCH_TRACK_GEOMETRY, 0x21);

    void *object =
        (reinterpret_cast<WorldSwitchButtonCtor>(SEAM_WorldSwitchButton_ctor))(memory, game, enabled, temp, id);
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(temp);
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(track);

    if (!object) {
        ui_heap_free(memory);
        return 0;
    }

    UiButtonView *button_view = static_cast<UiButtonView *>(object);
    button_view->owner = ui_screen_button_owner(screen);
    ui_element_set_visible(object, 1);

    return ui_shared_from_object(object, shared);
}

void *ui_create_option_label(void *screen, const char *text) {
    void *memory = ui_seam_heap_alloc(GUI_TEXT_ALLOC_SIZE);
    if (!memory) {
        return nullptr;
    }

    u32 str = 0;
    ui_seam_string_init(&str, text);

    void *object = (reinterpret_cast<GuiTextCtor>(SEAM_GuiText_ctor))(
        memory, ui_screen_game(screen), &str, *reinterpret_cast<void **>(SEAM_CreateWorldLabelColorPtr), 0, 2, 2, 0, 0);
    ui_seam_string_destroy(&str);

    if (!object) {
        ui_heap_free(memory);
        return nullptr;
    }

    ui_element_set_visible(object, 1);
    (static_cast<UiElementView *>(object))->active = 0;
    return object;
}

void ui_option_label_set_shadow(void *label, int enabled) {
    ui_text_style_set_shadow(label, enabled);
}

void ui_warning_set_message(void *warning, const char *message) {
    if (!warning) {
        return;
    }
    ui_seam_string_set(static_cast<u8 *>(warning) + WARNING_SCREEN_LABEL_OFFSET, message);
}
