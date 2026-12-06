#include "patch_notes_update_progress.h"
#include "../../update/update_service.h"
#include "game_views.h"
#include "seams.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"

namespace {
struct UpdateProgress {
    const void *const *vtable;
    u8 flags;
    bool installing;
    bool closing;
    void *chooser;
};

void noop(void *) {}

void destroy(UpdateProgress *handler) {
    reinterpret_cast<void (*)(void *)>(SEAM_GameHeap_freeIfNonNull)(handler);
}

void tick(UpdateProgress *handler) {
    const auto state = update_state();
    if (!handler->closing && state != UpdateState::Checking && state != UpdateState::Installing) {
        handler->closing = true;
        ui_present_schedule_pop(handler->chooser, 1);
    }
}

int status(const UpdateProgress *) {
    return 4;
}

void message(u32 *out, const UpdateProgress *handler) {
    if (handler->installing) {
        patch_notes_update_progress_message(handler, out);
    } else {
        ui_localized_string("numc3ds.update.checking", "Checking for updates...", out);
    }
}

const void *const handler_vtable[] = {
    reinterpret_cast<void *>(noop), reinterpret_cast<void *>(destroy), reinterpret_cast<void *>(noop),
    reinterpret_cast<void *>(tick), reinterpret_cast<void *>(noop),    reinterpret_cast<void *>(noop),
    reinterpret_cast<void *>(status), reinterpret_cast<void *>(noop),  reinterpret_cast<void *>(message),
    reinterpret_cast<void *>(noop), reinterpret_cast<void *>(noop),    reinterpret_cast<void *>(noop)};
}

bool patch_notes_update_progress_open(void *game, bool installing) {
    auto *chooser = game ? static_cast<MinecraftGameView *>(game)->screen_chooser : nullptr;
    if (!chooser) {
        return false;
    }
    auto *handler = static_cast<UpdateProgress *>(reinterpret_cast<GameAllocWithSelector>(
        SEAM_Heap_allocWithSelector)(sizeof(UpdateProgress), reinterpret_cast<void *>(SEAM_game_alloc_selector)));
    if (!handler) {
        return false;
    }
    *handler = {handler_vtable, 4, installing, false, chooser};
    u32 title = 0, label = 0;
    ui_seam_string_init(&title, "numc3ds.update.title");
    ui_seam_string_init(&label, installing ? "numc3ds.update.installing" : "numc3ds.update.checking");
    void *owned = handler;
    reinterpret_cast<void (*)(void *, const u32 *, const u32 *, void **)>(SEAM_ScreenChooser_pushProgressScreen)(
        chooser, &title, &label, &owned);
    ui_seam_string_destroy(&label);
    ui_seam_string_destroy(&title);
    if (owned) {
        destroy(handler);
        return false;
    }
    return true;
}

bool patch_notes_update_progress_matches(const void *handler) {
    return handler && *static_cast<const void *const *>(handler) == handler_vtable;
}

bool patch_notes_update_progress_has_bar(const void *handler) {
    return static_cast<const UpdateProgress *>(handler)->installing;
}

bool patch_notes_update_progress_message(const void *handler, u32 *out) {
    if (!static_cast<const UpdateProgress *>(handler)->installing) {
        return false;
    }
    switch (update_install_step()) {
    case UpdateInstallStep::Verifying:
        return ui_localized_string("numc3ds.update.verifying", "Checking installed files...", out);
    case UpdateInstallStep::Downloading:
        return ui_localized_string("numc3ds.update.downloading", "Downloading update...", out);
    case UpdateInstallStep::Applying:
        return ui_localized_string("numc3ds.update.applying", "Installing update...", out);
    }
    return ui_localized_string("numc3ds.update.installing", "Downloading and installing update...", out);
}
