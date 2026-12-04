#include "ui/framework/ui_types.h"
#include "../../resource_lifecycle.h"
#include "patch_notes_build_info.h"
#include "patch_notes_update.h"
#include "ui_runtime.h"
#include "ui_widgets.h"
#include "hook_manager.h"
#include "state.h"
#include "numc3ds_build.h"
#include "external_loader.h"

constinit static NuMC3DS_Hook render_hook{};
constinit static UiCachedText label{};
constinit static UiCachedText loader_label{};
static constexpr Color white = {1, 1, 1, 1};

static void render(void *screen, int touch_x, int touch_y, u32 flags, float tick) {
    (reinterpret_cast<void (*)(void *, int, int, u32, float)>(render_hook.trampoline))(screen, touch_x, touch_y,
                                                                                     flags, tick);
    patch_notes_update_render(screen, flags);
    if (!(flags & UI_SCREEN_TOP) || !resource_lifecycle_ready()) {
        return;
    }
    ui_cached_text_set(screen, &label, NUMC3DS_BUILD_LABEL);
    int available = (static_cast<UiPatchNotesScreenView *>(screen))->content_width - 16;
    if (available <= 0) {
        return;
    }
    int width = ui_cached_text_width_scaled(screen, &label, 1);
    float y = (static_cast<UiPatchNotesScreenView *>(screen))->content_y + 5;
    const char *loader_build = external_loader_build_label();
    if (loader_build) {
        ui_cached_text_set(screen, &loader_label, loader_build);
        int loader_width = ui_cached_text_width_scaled(screen, &loader_label, 1);
        if (loader_width > available) {
            ui_cached_text_draw_scaled(screen, &loader_label, 8, y - 12, 1,
                                       static_cast<float>(available) / loader_width, &white);
        } else {
            ui_cached_text_draw(screen, &loader_label, 8, y - 12, 1, &white);
        }
    }
    if (width > available) {
        ui_cached_text_draw_scaled(screen, &label, 8, y, 1, static_cast<float>(available) / width, &white);
    } else {
        ui_cached_text_draw(screen, &label, 8, y, 1, &white);
    }
}
int patch_notes_build_info_install() {
    const int result = patch_notes_update_install();
    if (result) {
        return result;
    }
    return hook_install_pair(&render_hook, SEAM_PatchNotesScreen_render, render, 0xE92D41F0u, 0xE3130040u);
}
