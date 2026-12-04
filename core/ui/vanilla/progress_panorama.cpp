#include "progress_panorama.h"
#include "resourcepack/resource_pack_panorama.h"
#include "ui_native_vtable.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_types.h"
#include "seams.h"

enum {
    SCREEN_INITIALIZE_SLOT = 2,
    SCREEN_PREPARE_SLOT = 67,
    SCREEN_DELETE_SLOT = 1,
    SCREEN_VTABLE_BYTES = 0x1A0,
    SCREEN_VTABLE_PREFIX_BYTES = 8,
    CUBEMAP_SCREEN_BYTES = 0x13C,
    SCREEN_CONTEXT_DISPLAY = 0x20,
};

using PrepareScreenFn = void (*)(void *, void *);
using InitializeScreenFn = void (*)(void *, int, int);

constinit static void *owner{}, *background{};
constinit static UiNativeVtable owner_vtable{};
constinit static PrepareScreenFn prepare_screen{};
constinit static bool background_ready{};

bool progress_panorama_active() {
    return owner != nullptr;
}

bool progress_panorama_ready(void *screen) {
    return screen == owner && background_ready && ui_resources_ready();
}

void progress_panorama_invalidate() {
    void *previous = background;
    background = nullptr;
    background_ready = false;
    if (previous) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(previous))[SCREEN_DELETE_SLOT])(previous);
    }
    resource_pack_panorama_begin_loading();
}

static void prepare_background(void *screen, void *context) {
    if (progress_panorama_is_top(context) && ui_resources_ready()) {
        if (!background) {
            auto *allocation = ui_seam_heap_alloc(CUBEMAP_SCREEN_BYTES);
            if (allocation) {
                reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_CubemapBackgroundScreen_ctor)(
                    allocation, ui_screen_game(screen), ui_screen_client(screen));
                background = allocation;
                const auto *view = static_cast<const UiScreenView *>(screen);
                // the cubemap initializer builds the face handles and mesh used by the renderer
                auto **vtable = *static_cast<void ***>(background);
                reinterpret_cast<InitializeScreenFn>(vtable[SCREEN_INITIALIZE_SLOT])(background, view->width,
                                                                                     view->height);
            }
        }
        background_ready = background && resource_pack_panorama_refresh(background, true);
        if (background_ready) {
            reinterpret_cast<PrepareScreenFn>(SEAM_CubemapBackgroundScreen_render)(background, context);
        }
    }
    prepare_screen(screen, context);
}

bool progress_panorama_is_top(const void *context) {
    return *reinterpret_cast<const unsigned *>(static_cast<const u8 *>(context) + SCREEN_CONTEXT_DISPLAY) ==
           UI_SCREEN_TOP;
}

void progress_panorama_end(void *screen) {
    if (screen != owner) {
        return;
    }
    if (owner_vtable.entries) {
        *static_cast<const void **>(owner) = owner_vtable.source_entries;
    }
    owner = nullptr;
    progress_panorama_invalidate();
    ui_native_vtable_destroy(&owner_vtable);
    prepare_screen = nullptr;
}

void progress_panorama_begin(void *screen) {
    if (owner) {
        progress_panorama_end(owner);
    }
    if (!ui_native_vtable_clone(&owner_vtable, *static_cast<void **>(screen), SCREEN_VTABLE_BYTES,
                                SCREEN_VTABLE_PREFIX_BYTES)) {
        return;
    }
    prepare_screen = reinterpret_cast<PrepareScreenFn>(static_cast<void **>(owner_vtable.entries)[SCREEN_PREPARE_SLOT]);
    if (!ui_native_vtable_patch(&owner_vtable, SCREEN_PREPARE_SLOT, reinterpret_cast<void *>(prepare_background),
                                nullptr)) {
        ui_native_vtable_destroy(&owner_vtable);
        prepare_screen = nullptr;
        return;
    }
    owner = screen;
    ui_native_vtable_apply(screen, 0, &owner_vtable);
}
