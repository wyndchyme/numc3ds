#include "../resource_lifecycle.h"
#include "resource_pack_panorama.h"
#include "resource_pack_title.h"
#include "seams.h"
#include "state.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "resource_pack_manager_view.h"

/* Layouts from ResourcePackManager_getResource and CubemapBackgroundScreen_buildCubemapResources */
enum {
    STACK_BEGIN_OFFSET = 4,
    STACK_END_OFFSET = 8,
    PANORAMA_BEGIN_OFFSET = 0xA4,
    PANORAMA_END_OFFSET = 0xA8,
    TEXTURE_GROUP_OFFSET = 0x58,
    TEXTURE_PTR_SIZE = 0x20,
    PANORAMA_FACE_COUNT = 6,
    CUBEMAP_FACE_COUNT = 12,
    PACK_HAS_RESOURCE_SLOT = 5
};

using PackHasResourceFn = int (*)(void *, const u32 *);

constinit static void *last_screen{};
constinit static u32 last_epoch{};
constinit static unsigned ready_faces{};
constinit static bool title_ready{};

static void face_path(char *output, const char *prefix, unsigned face, const char *extension) {
    unsigned length = 0;
    unsigned index = 0;
    while (prefix[length]) {
        output[length] = prefix[length];
        length++;
    }
    output[length++] = static_cast<char>('0' + face);
    while (extension[index]) {
        output[length++] = extension[index++];
    }
    output[length] = 0;
}

static int pack_has_panorama(void *pack, const char *prefix) {
    char path[64];
    u32 resource;
    if (!pack || !*static_cast<void ***>(pack)) {
        return 0;
    }
    PackHasResourceFn has_resource =
        reinterpret_cast<PackHasResourceFn>((*static_cast<void ***>(pack))[PACK_HAS_RESOURCE_SLOT]);
    if (!has_resource) {
        return 0;
    }
    for (unsigned face = 0; face < PANORAMA_FACE_COUNT; face++) {
        /* stock resindex lists logical .png paths alongside the .3dst files */
        face_path(path, prefix, face, ".png");
        ui_seam_string_init(&resource, path);
        int found = has_resource(pack, &resource);
        ui_seam_string_destroy(&resource);
        if (!found) {
            face_path(path, prefix, face, ".3dst");
            ui_seam_string_init(&resource, path);
            found = has_resource(pack, &resource);
            ui_seam_string_destroy(&resource);
        }
        if (!found) {
            return 0;
        }
    }
    return 1;
}

static const char *active_panorama_prefix(void *game) {
    static const char standard_prefix[] = "textures/gui/background/panorama_";
    static const char pack_prefix[] = "textures/ui/panorama_";
    void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
    if (!manager) {
        return standard_prefix;
    }
    void *stack = resource_pack_manager_view(manager)->merged_stack;
    if (!stack) {
        return standard_prefix;
    }
    u32 *entry = *reinterpret_cast<u32 **>(static_cast<u8 *>(stack) + STACK_BEGIN_OFFSET);
    u32 *end = *reinterpret_cast<u32 **>(static_cast<u8 *>(stack) + STACK_END_OFFSET);
    /* Respect native stack priority, Mario and Festive use textures/ui, and custom packs can use that layout or the
       usual Bedrock background directory */
    for (; entry && entry < end; entry += 2) {
        void *pack = reinterpret_cast<void *>(entry[0]);
        if (pack_has_panorama(pack, pack_prefix)) {
            return pack_prefix;
        }
        if (pack_has_panorama(pack, standard_prefix)) {
            return standard_prefix;
        }
    }
    return standard_prefix;
}

void resource_pack_panorama_begin_loading() {
    last_screen = nullptr;
    last_epoch = 0;
    ready_faces = 0;
    title_ready = false;
}

int resource_pack_panorama_refresh(void *screen, bool top_screen) {
    char path[64];
    u32 location[5];
    if (!screen || !ui_resources_ready()) {
        return 0;
    }
    const u32 epoch = resource_lifecycle_epoch();
    if (last_screen != screen || last_epoch != epoch) {
        last_screen = screen;
        last_epoch = epoch;
        ready_faces = 0;
        title_ready = false;
    }
    void *game = ui_screen_game(screen);
    u8 *begin = *reinterpret_cast<u8 **>(static_cast<u8 *>(screen) + PANORAMA_BEGIN_OFFSET);
    u8 *end = *reinterpret_cast<u8 **>(static_cast<u8 *>(screen) + PANORAMA_END_OFFSET);
    if (!game || !begin || !end || end - begin < CUBEMAP_FACE_COUNT * TEXTURE_PTR_SIZE) {
        return 0;
    }
    void *texture_group = *reinterpret_cast<void **>(static_cast<u8 *>(game) + TEXTURE_GROUP_OFFSET);
    if (!texture_group) {
        return 0;
    }
    if (top_screen && !title_ready) {
        title_ready = resource_pack_title_refresh(screen) != 0;
    }
    const unsigned first_face = top_screen ? 0 : PANORAMA_FACE_COUNT;
    const unsigned face_mask = ((1u << PANORAMA_FACE_COUNT) - 1u) << first_face;
    if ((ready_faces & face_mask) == face_mask) {
        return 1;
    }
    const char *prefix = top_screen ? active_panorama_prefix(game) : "textures/gui/background/nether_";
    auto deref = reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref);
    auto is_created = reinterpret_cast<int (*)(const void *)>(SEAM_TextureBase_isCreated);
    for (unsigned index = 0; index < PANORAMA_FACE_COUNT; index++) {
        const unsigned face = first_face + index;
        if (ready_faces & (1u << face)) {
            continue;
        }
        face_path(path, prefix, index, "");
        zero(location, sizeof(location));
        u32 texture[TEXTURE_PTR_SIZE / sizeof(u32)]{};
        reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor)(location, path, 0);
        reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit)(texture, texture_group, location, 0);
        void *image = deref(texture);
        if (!image || !is_created(image)) {
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_TextureGroup_getOrLoadTexture)(texture_group,
                                                                                                 location);
            image = deref(texture);
        }
        if (image && is_created(image)) {
            auto *destination = begin + face * TEXTURE_PTR_SIZE;
            reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor)(destination);
            reinterpret_cast<TexturePtrCopyCtor>(SEAM_TexturePtrCopyCtor)(destination, texture);
            ready_faces |= 1u << face;
        }
        reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor)(texture);
    }
    return (ready_faces & face_mask) == face_mask;
}
