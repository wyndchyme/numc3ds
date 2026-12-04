#include "game_views.h"
#include "ui_heap.h"
#include "ui_screen_vtables.h"
#include "../../resource_lifecycle.h"
#include "world_delete_confirmation.h"
#include "../framework/ui_native_vtable.h"
#include "../framework/ui_runtime.h"
#include "../../hook_manager.h"
#include "../../internal.h"

struct DeletePresentation {
    DeletePresentation *next;
    void *screen, *outer, *inner;
    UiNativeVtable vtable;
    unsigned epoch;
};

constinit static DeletePresentation *presentations{};
constinit static NuMC3DS_Hook constructor_hook{};

static DeletePresentation *find(void *screen) {
    for (DeletePresentation *entry = presentations; entry; entry = entry->next) {
        if (entry->screen == screen) {
            return entry;
        }
    }
    return nullptr;
}

static void clear_frame(DeletePresentation *entry) {
    if (entry->outer) {
        release_obj(entry->outer);
    }
    if (entry->inner) {
        release_obj(entry->inner);
    }
    entry->outer = entry->inner = nullptr;
}

static void render_background(void *screen, unsigned mask) {
    DeletePresentation *entry = find(screen);
    if (!entry || !(mask & UI_SCREEN_BOTTOM) || !ui_resources_ready()) {
        return;
    }
    using CreateLayer = void (*)(void **, void *, const int *, int, int, float, float);
    using DrawLayer = void (*)(void *, void *, float, float);
    if (entry->epoch != resource_lifecycle_epoch()) {
        clear_frame(entry);
    }
    if (!entry->outer) {
        unsigned factory[9] = {};
        int rectangle[4] = {56, 160, 8, 8};
        const int *dimensions = reinterpret_cast<const int *>(SEAM_Screen_bottomDimensions);
        const float *panel = reinterpret_cast<const float *>(SEAM_AchievementWarningScreen_panelSize);
        (reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_NinePatchFactory_ctor))(
            factory, (static_cast<MinecraftGameView *>(ui_screen_game(screen)))->textures,
            reinterpret_cast<void *>(SEAM_WorldSwitch_trackResource));
        (reinterpret_cast<CreateLayer>(SEAM_NinePatchFactory_createSymmetrical))(&entry->outer, factory, rectangle, 2,
                                                                                 2, static_cast<float>(dimensions[0]),
                                                                                 static_cast<float>(dimensions[1]));
        rectangle[0] = 80;
        rectangle[1] = 176;
        (reinterpret_cast<CreateLayer>(SEAM_NinePatchFactory_createSymmetrical))(&entry->inner, factory, rectangle, 3,
                                                                                 3, panel[0], panel[1]);
        entry->epoch = resource_lifecycle_epoch();
    }
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<void *>(SEAM_UiWhiteColor));
    if (entry->outer) {
        (reinterpret_cast<DrawLayer>(SEAM_NinePatchLayer_draw))(
            entry->outer, reinterpret_cast<void *>(SEAM_UiTessellator), 0.0f, 0.0f);
    }
    if (entry->inner) {
        (reinterpret_cast<DrawLayer>(SEAM_NinePatchLayer_draw))(
            entry->inner, reinterpret_cast<void *>(SEAM_UiTessellator), 6.0f, 30.0f);
    }
}

static void closed(void *screen) {
    DeletePresentation *entry = find(screen);
    if (!entry) {
        return;
    }
    const void *const *original = static_cast<const void *const *>(entry->vtable.source_entries);
    *static_cast<const void **>(screen) = original;
    for (DeletePresentation **link = &presentations; *link; link = &(*link)->next) {
        if (*link == entry) {
            *link = entry->next;
            break;
        }
    }
    (reinterpret_cast<void (*)(void *)>(original[SCREEN_VTBL_CLOSED]))(screen);
    clear_frame(entry);
    ui_native_vtable_destroy(&entry->vtable);
    ui_heap_free(entry);
}

static void *construct(void *memory, void *game, void *client, const void *summary) {
    void *screen = (reinterpret_cast<void *(*)(void *, void *, void *, const void *)>(constructor_hook.trampoline))(
        memory, game, client, summary);
    DeletePresentation *entry = static_cast<DeletePresentation *>(screen ? ui_heap_alloc(sizeof(*entry)) : nullptr);
    if (!entry) {
        return screen;
    }
    zero(entry, sizeof(*entry));
    entry->screen = screen;
    if (!ui_native_vtable_clone(&entry->vtable, *static_cast<void **>(screen), 0x1A4, 8) ||
        !ui_native_vtable_patch(&entry->vtable, SCREEN_VTBL_RENDER_BACKGROUND,
                                reinterpret_cast<void *>(render_background), nullptr) ||
        !ui_native_vtable_patch(&entry->vtable, SCREEN_VTBL_CLOSED, reinterpret_cast<void *>(closed), nullptr)) {
        ui_native_vtable_destroy(&entry->vtable);
        ui_heap_free(entry);
        return screen;
    }
    entry->next = presentations;
    presentations = entry;
    ui_native_vtable_apply(screen, 0, &entry->vtable);
    return screen;
}

int world_delete_confirmation_install() {
    return hook_install_pair(&constructor_hook, SEAM_DeleteWorldConfirmationScreen_ctor, construct, 0xE92D4FFFu,
                             0xE24DD05Cu);
}
