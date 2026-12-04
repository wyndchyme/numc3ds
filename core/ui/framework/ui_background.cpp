#include "ui_background.h"
#include "hook_manager.h"
#include "ui_types.h"
#include "seams.h"
#include "rt.h"

constinit static NuMC3DS_Hook dirt_render{};
constinit static NuMC3DS_Hook background_render{};

enum { BUILD_BACKGROUND_SLOT = 0x128 / 4, RENDER_BACKGROUND_SLOT = 0x130 / 4, MESH_WORDS = 0x64 / 4 };

struct BackgroundMesh {
    u32 mesh[MESH_WORDS];
    int width, height;
    int initialized;
};

constinit static BackgroundMesh backgrounds[2]{};

static void release_background(BackgroundMesh *background) {
    if (background->initialized) {
        (reinterpret_cast<void (*)(void *)>(SEAM_Mesh_dtor))(background->mesh);
    }
    zero(background, sizeof(*background));
}

void ui_background_invalidate() {
    for (unsigned index = 0; index < 2; index++) {
        release_background(&backgrounds[index]);
    }
}

static void on_background_render(void *screen, unsigned mask) {
    const u32 *vtable = *static_cast<const u32 **>(screen);
    if (vtable[BUILD_BACKGROUND_SLOT] != SEAM_Screen_buildDirtBackground ||
        vtable[RENDER_BACKGROUND_SLOT] != SEAM_Screen_renderDirtBackground) {
        (reinterpret_cast<void (*)(void *, unsigned)>(background_render.trampoline))(screen, mask);
        return;
    }
    unsigned index = mask == UI_SCREEN_TOP ? 0 : 1;
    const int *dimensions =
        reinterpret_cast<const int *>((index ? SEAM_Screen_bottomDimensions : SEAM_Screen_topDimensions));
    BackgroundMesh *background = &backgrounds[index];
    using MeshReady = int (*)(const void *);
    const auto ready = reinterpret_cast<MeshReady>(SEAM_Mesh_isReadyToRender);
    if (background->initialized &&
        (background->width != dimensions[0] || background->height != dimensions[1] || !ready(background->mesh))) {
        release_background(background);
    }
    if (!background->initialized) {
        (reinterpret_cast<void (*)(void *, void *, unsigned)>(SEAM_Screen_buildDirtBackground))(background->mesh,
                                                                                                screen, mask);
        background->width = dimensions[0];
        background->height = dimensions[1];
        background->initialized = 1;
    }
    (reinterpret_cast<void (*)(void *, unsigned, void *)>(vtable[RENDER_BACKGROUND_SLOT]))(screen, mask,
                                                                                           background->mesh);
}

static void on_dirt_render(void *screen, unsigned mask, void *mesh) {
    u32 location[5] = {};
    u32 texture[8] = {};
    void *group = (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getTextures))(
        (static_cast<UiScreenView *>(screen))->client);
    (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(location, "textures/gui/background", 0);
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(texture, group, location, 0);
    void *image = (reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref))(texture);
    if (image) {
        /* native dirt rendering requests a lazy texture and draws immediately
           resolve its image before the first draw, including the boot screen */
        (reinterpret_cast<void *(*)(void *)>(SEAM_Texture_getImageContainer))(image);
    }
    (reinterpret_cast<void (*)(void *, unsigned, void *)>(dirt_render.trampoline))(screen, mask, mesh);
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
}

int ui_background_install_hooks() {
    int result =
        hook_install_pair(&dirt_render, SEAM_Screen_renderDirtBackground, on_dirt_render, 0xE92D4070u, 0xE1A05000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&background_render, SEAM_Screen_renderBackground, on_background_render, 0xE92D4030u,
                             0xE1A04000u);
}
