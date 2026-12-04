#include "ui/framework/ui_types.h"
#include "game_views.h"
#include "world_thumbnail_ui.h"
#include "ui_sprite.h"
#include "world/world_thumbnail.h"
#include "world_transfer/world_transfer_fs.h"
#include "util/string_util.h"
#include "state.h"
#include "seams.h"

enum {
    WORLD_SELECTION_SUMMARIES_BEGIN = 0x114,
    WORLD_SELECTION_SUMMARIES_END = 0x118,
    WORLD_SUMMARY_IDENTIFIER = 0x20,
};

enum { WT_THUMBNAIL_SLOTS = 6 };

struct WtThumbnailSlot {
    char world_id[32];
    u32 resource[5];
    void *texture;
    void *sprite;
    void *group;
    u32 last_used;
    int loaded;
};

constinit static WtThumbnailSlot s_slots[WT_THUMBNAIL_SLOTS]{};
constinit static u32 s_tick{};
constinit static NuMC3DS_Hook s_render_hook{};

static void reset_slot(WtThumbnailSlot *slot) {
    ui_sprite_destroy(slot->sprite);
    /* resource paths are borrowed from the native intern table */
    zero(slot, sizeof(*slot));
}

static int thumbnail_world_id(void *card, char *out, unsigned cap) {
    unsigned length = 0;
    void *owner = (static_cast<UiButtonView *>(card))->owner;
    if (!owner) {
        return 0;
    }
    u8 *screen = static_cast<u8 *>(owner) - 0x0c;
    if (*reinterpret_cast<u32 *>(screen) != SEAM_WorldSelectionTabScreen_vtable_candidate) {
        return 0;
    }
    int button_id = (static_cast<UiButtonView *>(card))->id;
    if (button_id < 1) {
        return 0;
    }
    u8 *begin = *reinterpret_cast<u8 **>(screen + WORLD_SELECTION_SUMMARIES_BEGIN);
    u8 *end = *reinterpret_cast<u8 **>(screen + WORLD_SELECTION_SUMMARIES_END);
    unsigned int index = static_cast<unsigned>(button_id - 1);
    if (!begin || reinterpret_cast<u32>(end) < reinterpret_cast<u32>(begin) ||
        (reinterpret_cast<u32>(end) - reinterpret_cast<u32>(begin)) % 0xa0u ||
        index >= (reinterpret_cast<u32>(end) - reinterpret_cast<u32>(begin)) / 0xa0u) {
        return 0;
    }
    const char *id = reinterpret_cast<const char *>(begin) + index * 0xa0u + WORLD_SUMMARY_IDENTIFIER;
    while (length < 0x1eu && id[length]) {
        length++;
    }
    if (!length || length >= 0x1eu || length + 1 > cap) {
        return 0;
    }
    cp(out, id, length);
    out[length] = 0;
    return wt_fs_validate_relative(out);
}

void wt_thumbnail_ui_invalidate(const char *world_id) {
    for (int i = 0; i < WT_THUMBNAIL_SLOTS; i++) {
        if (!world_id || streq(s_slots[i].world_id, world_id)) {
            s_slots[i].world_id[0] = 0;
            s_slots[i].loaded = 0;
        }
    }
}

static void *thumbnail_sprite(void *game, const char *world_id) {
    WtThumbnailSlot *slot = nullptr;
    void *group;
    if (!game || !(group = (static_cast<MinecraftGameView *>(game))->textures)) {
        return nullptr;
    }
    s_tick++;
    for (int i = 0; i < WT_THUMBNAIL_SLOTS; i++) {
        WtThumbnailSlot *entry = &s_slots[i];
        if (entry->group && entry->group != group) {
            reset_slot(entry);
        }
        if (streq(entry->world_id, world_id)) {
            entry->last_used = s_tick;
            return entry->loaded ? entry->sprite : nullptr;
        }
        if (!slot || entry->last_used < slot->last_used) {
            slot = entry;
        }
    }
    slot->last_used = s_tick;
    slot->group = group;
    slot->loaded = 0;
    wt_fs_copy_text(slot->world_id, sizeof(slot->world_id), world_id);
    if (!wt_thumbnail_is_cached_world(world_id) && !wt_thumbnail_exists(world_id)) {
        return nullptr;
    }
    if (!slot->texture) {
        char name[32];
        unsigned length = 0;
        append(name, sizeof(name), &length, "numc3ds/wt_");
        append_int(name, sizeof(name), &length, static_cast<int>(slot - s_slots));
        (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(slot->resource, name, 1);
        slot->texture =
            (reinterpret_cast<void *(*)(void *, void *)>(SEAM_TextureGroup_getTexture))(group, slot->resource);
        if (!slot->texture) {
            slot->texture =
                (reinterpret_cast<void *(*)(void *, void *, int, int)>(SEAM_TextureGroup_createEmptyTexture))(
                    group, slot->resource, WT_THUMBNAIL_TEX_W, WT_THUMBNAIL_TEX_H);
        }
    }
    if (!slot->texture || !wt_thumbnail_load_into_texture(slot->texture, world_id)) {
        return nullptr;
    }
    if (!slot->sprite) {
        void *memory = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
            0xa8, reinterpret_cast<void *>(SEAM_game_alloc_selector));
        if (memory) {
            slot->sprite = (reinterpret_cast<SpriteCtorFn>(SEAM_Sprite_ctor))(
                memory, game, 0, 0, 45, 25, slot->resource, 0, 0, WT_THUMBNAIL_PIC_W, WT_THUMBNAIL_PIC_H);
        }
        if (!slot->sprite) {
            if (memory) {
                (reinterpret_cast<void (*)(void *)>(SEAM_operator_delete))(memory);
            }
            return nullptr;
        }
    }
    slot->loaded = 1;
    return slot->sprite;
}

static void on_world_card_render(void *card) {
    char world_id[32];
    void *original = (static_cast<UiWorldCardView *>(card))->sprite;
    void *replacement = nullptr;
    if (original && thumbnail_world_id(card, world_id, sizeof(world_id))) {
        replacement = thumbnail_sprite((static_cast<UiButtonView *>(card))->game, world_id);
    }
    if (replacement) {
        (static_cast<UiWorldCardView *>(card))->sprite = replacement;
    }
    (reinterpret_cast<void (*)(void *)>(s_render_hook.trampoline))(card);
    if (replacement) {
        (static_cast<UiWorldCardView *>(card))->sprite = original;
    }
}

int wt_thumbnail_ui_install() {
    s_render_hook.target = SEAM_WorldSelectionTabScreen_render;
    s_render_hook.replacement = reinterpret_cast<u32>(on_world_card_render);
    s_render_hook.expected[0] = 0xE92D41F0u;
    s_render_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&s_render_hook);
}

void wt_thumbnail_ui_remove() {
    if (s_render_hook.trampoline) {
        s->host.remove_hook(&s_render_hook);
    }
    zero(&s_render_hook, sizeof(s_render_hook));
    for (int i = 0; i < WT_THUMBNAIL_SLOTS; i++) {
        reset_slot(&s_slots[i]);
    }
    zero(s_slots, sizeof(s_slots));
    s_tick = 0;
}
