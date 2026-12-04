#include "ui/framework/ui_resource_views.h"
#include "item/map_saved_data_view.h"
#include "game_views.h"
#include "../../seams.h"
#include "map_preview_texture.h"
#include "internal.h"
#include "item/map_item.h"
#include "render/map/map_texture.h"

constinit static struct {
    u32 resource[5], reference[8];
    void *group, *texture, *data, *pixels;
    int dirty, reference_ready, blank;
} preview{};

void map_preview_texture_reset() {
    if (preview.reference_ready) {
        (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(preview.reference);
    }
    zero(&preview, sizeof(preview));
}

void map_preview_texture_dirty(void *data) {
    if (data == preview.data) {
        preview.dirty = 1;
    }
}

int map_preview_texture_begin(MapPreviewTexture *binding, void *game, void *sprite, void *data) {
    binding->sprite = nullptr;
    if (!game || !sprite) {
        return 0;
    }
    void *group = (static_cast<MinecraftGameView *>(game))->textures;
    if (!group) {
        return 0;
    }
    if (preview.group != group) {
        map_preview_texture_reset();
    }
    void *pixels;
    pixels = data ? (static_cast<MapSavedDataView *>(data))->pixels : nullptr;
    if (data && (!pixels || reinterpret_cast<u32>(pixels) < SEAM_Process_imageBase)) {
        return 0;
    }
    if (preview.data != data || preview.pixels != pixels || preview.blank != (data == nullptr)) {
        map_preview_texture_reset();
        preview.group = group;
        preview.data = data;
        preview.pixels = pixels;
        preview.blank = data == nullptr;
        preview.dirty = 1;
    }
    if (!preview.reference_ready) {
        if (data) {
            if (!map_texture_resource(preview.resource, data)) {
                return 0;
            }
            preview.texture = map_texture_upload(group, preview.resource, data);
            if (!preview.texture) {
                return 0;
            }
            preview.dirty = 0;
        } else {
            (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(preview.resource,
                                                                                 "numc3ds/held_map_blank", 1);
            preview.texture =
                (reinterpret_cast<void *(*)(void *, void *)>(SEAM_TextureGroup_getTexture))(group, preview.resource);
            if (!preview.texture || preview.texture == group ||
                reinterpret_cast<u32>(preview.texture) < SEAM_Process_imageBase) {
                preview.texture =
                    (reinterpret_cast<void *(*)(void *, void *, int, int)>(SEAM_TextureGroup_createEmptyTexture))(
                        group, preview.resource, 128, 128);
            }
            if (!preview.texture || preview.texture == group ||
                reinterpret_cast<u32>(preview.texture) < SEAM_Process_imageBase) {
                return 0;
            }
            map_fill_blank_texture(preview.texture);
            preview.dirty = 0;
        }
        (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(preview.reference, group, preview.resource,
                                                                            0);
        preview.reference_ready = 1;
    }
    if (data) {
        if (preview.dirty) {
            preview.texture = map_texture_upload(group, preview.resource, data);
            if (!preview.texture) {
                return 0;
            }
            preview.dirty = 0;
        }
    }
    cp(binding->saved, static_cast<u8 *>((static_cast<UiSpriteView *>(sprite))->texture), sizeof(binding->saved));
    cp(static_cast<u8 *>((static_cast<UiSpriteView *>(sprite))->texture), preview.reference, sizeof(preview.reference));
    binding->sprite = sprite;
    return 1;
}

void map_preview_texture_end(MapPreviewTexture *binding) {
    if (!binding->sprite) {
        return;
    }
    cp(preview.reference, static_cast<u8 *>((static_cast<UiSpriteView *>(binding->sprite))->texture),
       sizeof(preview.reference));
    cp(static_cast<u8 *>((static_cast<UiSpriteView *>(binding->sprite))->texture), binding->saved,
       sizeof(binding->saved));
    binding->sprite = nullptr;
}
