#include "ui_types.h"
#include "world/storage/level_settings_view.h"
#include "world/world_rules.h"
#include "world_size_choices.h"
#include "world_settings_ui.h"
#include "../../rt.h"
#include "../../hook_manager.h"
#include "../components/ui_warning_dialog.h"

constinit static NuMC3DS_Hook size_hook{}, destroy_hook{};
constinit static UiWarningDialog *size_warning{};
constinit static void *warning_owner{};
constinit static u8 previous_size{};

enum { INFINITE_CHOICE = 3 };

static void reset_size(UiWorldSettingsScreenView *screen, u8 size) {
    screen->selected_world_size = size;
    void *control = screen->size_choice.object;
    if (control) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_DropdownButton_setSelectedIndex))(control, size);
    }
}

static void size_confirmed(void *context, UiWarningDialogChoice choice) {
    size_warning = nullptr;
    if (context == warning_owner) {
        auto *screen = static_cast<UiWorldSettingsScreenView *>(context);
        if (choice == UI_WARNING_YES) {
            screen->selected_world_size = WORLD_SIZE_INFINITE;
        } else {
            reset_size(screen, previous_size);
        }
    }
    warning_owner = nullptr;
}

static void set_size(void *screen, unsigned choice) {
    auto *view = static_cast<UiWorldSettingsScreenView *>(screen);
    if (choice != INFINITE_CHOICE) {
        view->selected_world_size = static_cast<u8>(choice);
        return;
    }
    if (size_warning || view->selected_world_size == WORLD_SIZE_INFINITE) {
        return;
    }
    previous_size = view->selected_world_size;
    warning_owner = screen;
    size_warning = ui_warning_dialog_open(
        screen, "createWorldScreen.infiniteWarning",
        "Infinite worlds are experimental. Stability is not guaranteed at far distances. Continue?", size_confirmed,
        screen);
    if (!size_warning) {
        warning_owner = nullptr;
        reset_size(view, previous_size);
    }
}

static void *build_choices(void *control, const char *const *keys, int, void *listener) {
    const char *choices[] = {keys[0], keys[1], keys[2], "createWorldScreen.levelSize.infinite"};
    return (reinterpret_cast<void *(*)(void *, const char *const *, int, void *)>(SEAM_DropdownButton_buildChoices))(
        control, choices, sizeof(choices) / sizeof(choices[0]), listener);
}

static void *destroy_screen(void *screen) {
    if (warning_owner == screen) {
        warning_owner = nullptr;
        if (size_warning) {
            UiWarningDialog *warning = size_warning;
            size_warning = nullptr;
            ui_warning_dialog_cancel(warning);
        }
    }
    return (reinterpret_cast<void *(*)(void *)>(destroy_hook.trampoline))(screen);
}

void world_size_choices_apply_creation(void *settings) {
    if (world_settings_current_kind() != 1 || (static_cast<LevelSettingsView *>(settings))->world_size == 3) {
        return;
    }
    void *screen = world_settings_current_screen();
    if (screen && (static_cast<UiWorldSettingsScreenView *>(screen))->selected_world_size == WORLD_SIZE_INFINITE) {
        auto *creation = static_cast<LevelSettingsView *>(settings);
        creation->world_size = WORLD_SIZE_INFINITE;
        creation->generator = world_infinite_generator(creation->generator);
    }
}

int world_size_choices_install() {
    int result = hook_manager_patch_call(SEAM_CreateWorldScreen_buildSizeChoicesCall, 0xEB078813u,
                                         reinterpret_cast<u32>(build_choices));
    if (!result) {
        result = hook_install_pair(&size_hook, SEAM_CreateWorldScreen_setSize, set_size, 0xE5C011BCu, 0xE12FFF1Eu);
    }
    if (!result) {
        result = hook_install_layer_pair(&destroy_hook, SEAM_CreateWorldScreen_sizeDtor, destroy_screen, 0xE92D4070u,
                                         0xE59F6040u);
    }
    return result;
}
