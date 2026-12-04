#include "world_game_mode_choices.h"
#include <cstddef>
#include "internal.h"
#include "hook_manager.h"
#include "ui_types.h"

enum {
    DROPDOWN_LISTENER = 0xC4,
};

static void *build_game_mode_choices(void *control, const char *const *keys, int, void *listener) {
    const char *choices[] = {keys[0], keys[1], "createWorldScreen.gameMode.adventure"};
    return (reinterpret_cast<void *(*)(void *, const char *const *, int, void *)>(SEAM_DropdownButton_buildChoices))(
        control, choices, sizeof(choices) / sizeof(choices[0]), listener);
}

static void restore_game_mode_choice(void *control, int selected) {
    if (control) {
        void *listener = *reinterpret_cast<void **>(static_cast<u8 *>(control) + DROPDOWN_LISTENER);
        if (listener) {
            UiWorldSettingsScreenView *screen = reinterpret_cast<UiWorldSettingsScreenView *>(
                static_cast<u8 *>(listener) - offsetof(UiWorldSettingsScreenView, game_mode));
            selected = screen->selected_game_mode;
        }
    }
    (reinterpret_cast<void (*)(void *, int)>(SEAM_DropdownButton_setSelectedIndex))(control, selected);
}

int world_game_mode_choices_install() {
    constexpr u32 flat_locks[] = {SEAM_WorldSettingsScreen_flatGameModeSetupLock,
                                  SEAM_WorldSettingsScreen_flatGameModeSelectionLock,
                                  SEAM_EditWorldScreen_flatGameModeSelectionLock};
    for (u32 site : flat_locks) {
        if (hook_manager_patch_pointer(site, 0x03A01000u, 0x03A01001u)) {
            return 1;
        }
    }
    return hook_manager_patch_call(SEAM_WorldSettingsScreen_buildGameModeChoicesCall, 0xEB073418u,
                                   reinterpret_cast<u32>(build_game_mode_choices)) ||
           hook_manager_patch_call(SEAM_WorldSettingsScreen_setupGameModeSelectionCall, 0xEB0732F6u,
                                   reinterpret_cast<u32>(restore_game_mode_choice)) ||
           hook_manager_patch_call(SEAM_WorldSettingsScreen_restoreGameModeSelectionCall, 0xEB073456u,
                                   reinterpret_cast<u32>(restore_game_mode_choice)) ||
           hook_manager_patch_call(SEAM_EditWorldScreen_saveGameModeSelectionCall, 0xEB0C484Cu,
                                   reinterpret_cast<u32>(restore_game_mode_choice));
}
