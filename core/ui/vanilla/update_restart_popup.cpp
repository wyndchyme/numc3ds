#include "update_restart_popup.h"
#include "../../update/update_service.h"
#include "hook_manager.h"
#include "ui_controls.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"

namespace {
constinit NuMC3DS_Hook release_hook{};
constinit NuMC3DS_Hook tips_hook{};
constinit bool building{};

constexpr unsigned last_seen_release_offset = 0x1E4;
constexpr Color popup_veil{0, 0, 0, 0.314f};

void build_popup(void *screen) {
    auto build = reinterpret_cast<void (*)(void *)>(SEAM_MainMenu_patchPopupBuild);
    if (!update_restart_popup_locked()) {
        build(screen);
        return;
    }
    auto *options = static_cast<u8 *>(reinterpret_cast<void *(*)(void *)>(
        SEAM_MinecraftGame_getOptions)(ui_screen_game(screen)));
    auto &last_seen = *reinterpret_cast<int *>(options + last_seen_release_offset);
    const int saved = last_seen;
    last_seen = 0;
    building = true;
    build(screen);
    building = false;
    last_seen = saved;
}

template <bool Title> void *popup_text(void *out, void *key, void *arguments) {
    if (!building) {
        return reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(out, key, arguments);
    }
    ui_localized_string(Title ? "numc3ds.update.title" : "numc3ds.update.restart",
                        Title ? "NuMC3DS Update" : "Update installed. Please close and reopen Minecraft.",
                        static_cast<u32 *>(out));
    return out;
}

void handle_release(void *screen, int button, int event) {
    if (!update_restart_popup_locked()) {
        reinterpret_cast<void (*)(void *, int, int)>(release_hook.trampoline)(screen, button, event);
    }
}

void controller_tips(void *screen) {
    if (update_restart_popup_locked()) {
        ui_fill(screen, 0, 0, UI_SCREEN_TOP_WIDTH, UI_SCREEN_HEIGHT, &popup_veil);
    } else {
        reinterpret_cast<void (*)(void *)>(tips_hook.trampoline)(screen);
    }
}
}

bool update_restart_popup_locked() {
    return update_state() == UpdateState::Restart;
}

void update_restart_popup_open(void *chooser) {
    reinterpret_cast<void (*)(void *, int)>(SEAM_ScreenChooser_openMainMenuScreen)(chooser, 0);
}

int update_restart_popup_install() {
    int result = hook_manager_patch_call(SEAM_MainMenu_patchPopupBuildCall, 0xEBFFFCD6u,
                                         reinterpret_cast<u32>(build_popup));
    if (!result) {
        result = hook_manager_patch_call(SEAM_MainMenu_patchPopupTitleCall, 0xEBFABB77u,
                                         reinterpret_cast<u32>(popup_text<true>));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_MainMenu_patchPopupMessageCall, 0xEBFABB67u,
                                         reinterpret_cast<u32>(popup_text<false>));
    }
    if (!result) {
        result = hook_install_pair(&release_hook, SEAM_MainMenu_handleMenuRelease, handle_release,
                                   0xE92D47F0u, 0xE24DD008u);
    }
    if (!result) {
        result = hook_install_pair(&tips_hook, SEAM_MainMenu_patchPopupControllerTips, controller_tips,
                                   0xE92D41F0u, 0xE1A04000u);
    }
    return result;
}
